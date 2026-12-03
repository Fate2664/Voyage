#include "HullBuoyancyComponent.h"

#include "DrawDebugHelpers.h"
#include "IOceanWaveQuery.h"
#include "OceanDebug.h"
#include "OceanStateSubsystem.h"
#include "VoyageOcean.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "PhysicsEngine/BodySetup.h"
class UPrimitiveComponent;


namespace
{
	constexpr double WaterVelocityDt = 0.05;
}

UHullBuoyancyComponent::UHullBuoyancyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}


void UHullBuoyancyComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!SetupHull())
	{
		SetComponentTickEnabled(false);
		return;
	}
	BuildSamplePoints();
}

bool UHullBuoyancyComponent::SetupHull()
{
	Hull = Cast<UPrimitiveComponent>(GetAttachParent());
	if (!Hull)
	{
		Hull = Cast<UPrimitiveComponent>(GetOwner()->GetRootComponent());
	}
	FitLength = HullLength;
	FitBeam = HullBeam;
	FitKeel = KeelZ;
	FitCenterX = HullCenterX;
	if (bAutoFitFromCollision)
	{
		const UBodySetup* Setup = Hull->GetBodySetup();
		const FBox Box = Setup ? Setup->AggGeom.CalcAABB(FTransform::Identity) : FBox(ForceInit);
		if (Box.IsValid)
		{
			FitLength = Box.GetSize().X;
			FitBeam = Box.GetSize().Y;
			FitKeel = Box.Min.Z;
			FitCenterX = Box.GetCenter().X;
		}
	}
	return true;
}

void UHullBuoyancyComponent::BuildSamplePoints()
{
	LocalPoints.Reset();
	if (CustomSamplePoints.Num() > 0)
	{
		LocalPoints = CustomSamplePoints;
	}
	else
	{
		const double Length = FitLength * FootprintScale;
		const double Beam = FitBeam * FootprintScale;
		for (int32 i = 0; i < PointsAlong; i++)
		{
			const double U = (i + 0.5) / PointsAlong * 2.0 - 1.0;
			const double EndT = EndTaper > 0.f
				                    ? FMath::Clamp((FMath::Abs(U) - (1.0 - EndTaper)) / EndTaper, 0.0, 1.0)
				                    : 0.0;
			const double HalfBeam = 0.5 * Beam * (1.0 - 0.6 * EndT);
			for (int32 j = 0; j < PointsAcross; j++)
			{
				const double V = (j + 0.5) / PointsAcross * 2.0 - 1.0;
				LocalPoints.Add(FVector(FitCenterX + U * 0.5 * Length, V * HalfBeam, FitKeel));
			}
		}
	}
	const int32 N = LocalPoints.Num();
	QueryXY.SetNum(N);
	SamplesNow.SetNum(N);
	SamplesPrev.SetNum(N);

	const FVector Com = Hull->GetComponentTransform().InverseTransformPosition(Hull->GetCenterOfMass());
	FVector2D Mean(0.0, 0.0);
	for (const FVector& P : LocalPoints) { Mean += FVector2D(P.X, P.Y); }
	Mean /= double(N);
	double Sxx = 0.0, Syy = 0.0;
	for (const FVector& P : LocalPoints)
	{
		Sxx += FMath::Square(P.X - Mean.X);
		Syy += FMath::Square(P.Y - Mean.Y);
	}
	const double AlphaX = Sxx > 1.0 ? N * (Com.X - Mean.X) / Sxx : 0.0;
	const double AlphaY = Syy > 1.0 ? N * (Com.Y - Mean.Y) / Syy : 0.0;
	Weights.SetNum(N);
	double Sum = 0.0;
	bool bClamped = false;
	for (int32 i = 0; i < N; i++)
	{
		const double W = 1.0 + AlphaX * (LocalPoints[i].X - Mean.X) + AlphaY * (LocalPoints[i].Y - Mean.Y);
		bClamped |= W < 0.1;
		Weights[i] = FMath::Max(0.1, W);
		Sum += Weights[i];
	}
	for (double& W : Weights) { W *= N / Sum; }
	double SumWY2 = 0.0;
	for (int32 i = 0; i < N; i++) { SumWY2 += Weights[i] * FMath::Square(LocalPoints[i].Y - Com.Y); }
	const double BM = SumWY2 / (N * DesignDraft);
	const double KB = 0.5 * DesignDraft;
	const double KG = Com.Z - FitKeel;
	EstimatedGM = BM + KB - KG;
	UE_LOG(LogOcean, Log,
	       TEXT("%s hull: %d points, L=%.0fm B=%.0fm keelZ=%.0fcm  mass=%.0ft  COM local=(%.0f, %.0f, %.0f)  GM~%.2fm%s"
	       ),
	       *GetNameSafe(GetOwner()), N, FitLength / 100.0, FitBeam / 100.0, FitKeel, Hull->GetMass() / 1000.0,
	       Com.X, Com.Y, Com.Z, EstimatedGM / 100.0,
	       EstimatedGM <= 0.0 ? TEXT("  <-- UNSTABLE: lower the centre of mass") : TEXT(""));
}

void UHullBuoyancyComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                           FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const UOceanStateSubsystem* Ocean = UOceanStateSubsystem::Get(this);
	if (!Ocean || !Hull || LocalPoints.Num() == 0 || !Hull->IsSimulatingPhysics())
	{
		return;
	}
	if (!Hull->IsAnyRigidBodyAwake())
	{
		Hull->WakeAllRigidBodies();
	}
	const int32 N = LocalPoints.Num();
	const FTransform& Xf = Hull->GetComponentTransform();
	const FVector Up = Xf.GetUnitAxis(EAxis::Z);
	const FVector Fwd = Xf.GetUnitAxis(EAxis::X);
	const FVector Right = Xf.GetUnitAxis(EAxis::Y);
	TArray<FVector> World;
	World.SetNumUninitialized(N);
	for (int32 i = 0; i < N; i++)
	{
		World[i] = Xf.TransformPosition(LocalPoints[i]);
		QueryXY[i] = FVector2D(World[i].X, World[i].Y);
	}
	const IOceanWaveQuery& Query = Ocean->GetWaveQuery();
	const double Time = Ocean->GetOceanTime();
	Query.SampleSurface(QueryXY, Time, SamplesNow);
	Query.SampleSurface(QueryXY, Time - WaterVelocityDt, SamplesPrev);
	const double M = Hull->GetMass();
	const double G = -GetWorld()->GetGravityZ();
	const double InvAM = 1.0 / (1.0 + AddedMassFactor);
	const double K = M * G / (N * DesignDraft);
	const double Omega = FMath::Sqrt(G / DesignDraft * InvAM);
	const double C = 2.0 * HeaveDampingRatio * M * (1.0 + AddedMassFactor) * Omega / N;
	const double PointMass = M / N;
	TArray<FVector> Forces;
	Forces.SetNumZeroed(N);
	int32 Wet = 0;
	double DraftSum = 0.0;
	for (int32 i = 0; i < N; i++)
	{
		const double Depth = SamplesNow[i].Height - World[i].Z;
		if (Depth <= 0.0)
		{
			continue;
		}
		++Wet;
		DraftSum += Depth;
		const double Sub = FMath::Min(Depth, double(HullDepth));
		const double WetFrac = FMath::Min(1.0, Sub / DesignDraft);
		const FVector PointVel = Hull->GetPhysicsLinearVelocityAtPoint(World[i]);
		const double WaterVz = (SamplesNow[i].Height - SamplesPrev[i].Height) / WaterVelocityDt;
		const double Fz = Weights[i] * (K * Sub - C * WetFrac * (PointVel.Z - WaterVz));
		FVector Drag = -PointMass * WetFrac * (LongitudinalDrag * FVector::DotProduct(PointVel, Fwd) * Fwd + LateralDrag
			* FVector::DotProduct(PointVel, Right) * Right);
		Drag.Z = 0.0;
		const FVector F = (FVector(0.0, 0.0, Fz) + Drag) * InvAM;
		Forces[i] = F;
		Hull->AddForceAtLocation(F, World[i] + Up * (0.5 * Sub));
	}
	Hull->AddForce(FVector(0.0, 0.0, M * G * (1.0 - InvAM)));
	SubmergedFraction = float(Wet) / float(N);
#if ENABLE_DRAW_DEBUG
	if (OceanDebug::CVarDrawBuoyancy.GetValueOnGameThread() > 0)
	{
		DrawDebug(World, Forces, Wet > 0 ? DraftSum / Wet : 0.0);
	}
#endif
}

void UHullBuoyancyComponent::DrawDebug(const TArray<FVector>& WorldPoints, const TArray<FVector>& Forces,
                                       double MeanDraft) const
{
#if ENABLE_DRAW_DEBUG
	UWorld* World = GetWorld();
	const double M = Hull->GetMass();
	const double ForceScale = 1500.0 / FMath::Max(1.0, M * -World->GetGravityZ() / WorldPoints.Num());
	for (int32 i = 0; i < WorldPoints.Num(); i++)
	{
		const bool bWet = !Forces[i].IsNearlyZero();
		DrawDebugPoint(World, WorldPoints[i], 12.f, bWet ? FColor::Green : FColor::Red, false, -1.f, SDPG_Foreground);
		if (bWet)
		{
			DrawDebugLine(World, WorldPoints[i], WorldPoints[i] + Forces[i] * ForceScale, FColor::Cyan, false, -1.f,
			              SDPG_Foreground, 3.f);
		}
	}
	if (GEngine && OceanDebug::CVarDrawBuoyancy.GetValueOnGameThread() >= 2)
	{
		const FRotator Rot = Hull->GetComponentRotation();
		const FVector Vel = Hull->GetPhysicsLinearVelocity();
		GEngine->AddOnScreenDebugMessage(0x0CEA0100, 0.f, FColor::Green,
		                                 FString::Printf(
			                                 TEXT(
				                                 "Hull %s  mass=%.0ft  wet=%d/%d  draft=%.1fm (design %.1fm)  GM~%.2fm  roll=%.1f pitch=%.1f  heave v=%.2fm/s  speed=%.1fkn"),
			                                 *GetNameSafe(GetOwner()), M / 1000.0,
			                                 FMath::RoundToInt(SubmergedFraction * WorldPoints.Num()),
			                                 WorldPoints.Num(),
			                                 MeanDraft / 100.0, DesignDraft / 100.0, EstimatedGM / 100.0,
			                                 Rot.Roll, Rot.Pitch, Vel.Z / 100.0, Vel.Size2D() / 51.44));
	}
#endif
}
