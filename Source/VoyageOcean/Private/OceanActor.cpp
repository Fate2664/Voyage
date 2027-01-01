#include "OceanActor.h"

#include "OceanDebug.h"
#include "OceanFFTSpectrum.h"
#include "OceanStateSubsystem.h"
#include "ProceduralMeshComponent.h"
#include "VoyageOcean.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "OceanPreset.h"
#include "UObject/ObjectSaveContext.h"
#if WITH_EDITOR
#include "Editor.h"
#include "LevelEditorViewport.h"
#include "IAssetTools.h"
#include "Factories/DataAssetFactory.h"
#endif

namespace
{
	const FName NormalStrengthParam(TEXT("OceanNormalStrength"));
	const FName LODCenterParam(TEXT("OceanLODCenter"));
	const FName LODParamsParam(TEXT("OceanLODParams"));
	const FName WindParam(TEXT("OceanWind"));
	const FName TimeParam(TEXT("OceanTime"));
	const FName FFTSizesParam(TEXT("OceanFFTSizes"));
	const FName FFTDispParams[] = {TEXT("OceanDisp0"), TEXT("OceanDisp1"), TEXT("OceanDisp2")};
	const FName FFTDerivParams[] = {TEXT("OceanDeriv0"), TEXT("OceanDeriv1"), TEXT("OceanDeriv2")};
	const FName FFTSlopesParam(TEXT("OceanFFTSlopes"));
	const FName FFTShapeParam(TEXT("OceanFFTShape"));
}


AOceanActor::AOceanActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; //After the camera has updated this frame
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("OceanMesh"), true);
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
}

void AOceanActor::BeginPlay()
{
	Super::BeginPlay();
	SetActorRotation(FRotator::ZeroRotator);
	SetActorScale3D(FVector::OneVector);
	EnsureSetup();
	UpdateFollow();
}

void AOceanActor::UpdateFollow()
{
	const FVector View = GetViewLocation();
	const UOceanStateSubsystem* Ocean = UOceanStateSubsystem::Get(this);
	const double SeaLevel = Ocean ? Ocean->GetSeaLevel() : 0.0;
	const FVector Target(FMath::GridSnap(View.X, SnapStep), FMath::GridSnap(View.Y, SnapStep), SeaLevel);
	if (!GetActorLocation().Equals(Target, 0.1))
	{
		SetActorLocation(Target);
	}
	if (MID)
	{
		MID->SetVectorParameterValue(LODCenterParam, FLinearColor(float(View.X), float(View.Y), 0.f, 0.f));
		if (Ocean)
		{
			const FOceanSeaState& Sea = Ocean->GetSeaState();
			const double Rad = FMath::DegreesToRadians(double(Sea.WindDirection));
			const FOceanFFTData* FFTInfo = Ocean->GetFFTData();
			const double Hs = FFTInfo ? FFTInfo->SignificantHeight : 0.0;
			MID->SetVectorParameterValue(WindParam, FLinearColor(float(FMath::Cos(Rad)), float(FMath::Sin(Rad)),
			                                                     Sea.WindSpeed, float(Hs)));
			MID->SetScalarParameterValue(TimeParam, float(Ocean->GetOceanTime()));
			FLinearColor TileSizes(0.f, 0.f, 0.f, 0.f);
			FLinearColor Slopes(0.f, 0.f, 0.f, 0.f);
			if (const FOceanFFTData* FFT = Ocean->GetFFTData())
			{
				TileSizes = FLinearColor(float(FFT->Cascades[0].TileSize), float(FFT->Cascades[1].TileSize),
				                         float(FFT->Cascades[2].TileSize), float(FFT->Size));
				Slopes = FLinearColor(float(FFT->Cascades[0].RMSSlope), float(FFT->Cascades[1].RMSSlope),
				                      float(FFT->Cascades[2].RMSSlope), 0.f);
			}
			MID->SetVectorParameterValue(FFTSizesParam, TileSizes);
			MID->SetVectorParameterValue(FFTSlopesParam, Slopes);
			const FOceanCrestShape& Shape = Ocean->GetCrestShape();
			MID->SetVectorParameterValue(FFTShapeParam, FLinearColor(float(Shape.Strength), float(Shape.Hs), 0.f, 0.f));
		}
	}
}

FVector AOceanActor::GetViewLocation() const
{
#if WITH_EDITOR
	if (GetWorld() && GetWorld()->WorldType == EWorldType::Editor && GCurrentLevelEditingViewportClient)
	{
		return GCurrentLevelEditingViewportClient->GetViewLocation();
	}
#endif

	if (const UWorld* World = GetWorld())
	{
		if (const APlayerController* PC = World->GetFirstPlayerController())
		{
			if (PC->PlayerCameraManager)
			{
				return PC->PlayerCameraManager->GetCameraLocation();
			}
		}
	}
	return GetActorLocation();
}

void AOceanActor::EnsureSetup()
{
	if (!Mesh || IsTemplate())
	{
		return;
	}
	if (bMeshDirty || Mesh->GetNumSections() == 0)
	{
		BuildMesh();
		bMeshDirty = false;
	}
	if (!OceanMaterial)
	{
		return;
	}
	if (!MID || MID->Parent != OceanMaterial)
	{
		MID = UMaterialInstanceDynamic::Create(OceanMaterial, this);
		bTextureBound = false;
	}
	Mesh->SetMaterial(0, MID);
	ApplyMaterialParams();
	MID->SetVectorParameterValue(LODParamsParam,
	                             FLinearColor(InnerSpacing, float(InnerHalfSize), float(SnapStep * 0.5),
	                                          MinSamplesPerWave));
	if (!bTextureBound)
	{
		const UOceanStateSubsystem* Ocean = UOceanStateSubsystem::Get(this);
		if (Ocean && Ocean->GetFFTDisplacement(0))
		{
			for (int32 C = 0; C < FOceanFFTData::NumCascades; C++)
			{
				if (UTextureRenderTarget2D* Disp = Ocean->GetFFTDisplacement(C))
				{
					MID->SetTextureParameterValue(FFTDispParams[C], Disp);
				}
				if (UTextureRenderTarget2D* Deriv = Ocean->GetFFTDerivatives(C))
				{
					MID->SetTextureParameterValue(FFTDerivParams[C], Deriv);
				}
			}
			bTextureBound = true;
		}
	}
}

void AOceanActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bMeshDirty || !bTextureBound)
	{
		EnsureSetup();
	}
	if (OceanDebug::CVarFreezeMesh.GetValueOnGameThread() == 0)
	{
		UpdateFollow();
	}
}

void AOceanActor::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
#if WITH_EDITOR
	if (!IsTemplate() && GetWorld() && GetWorld()->WorldType == EWorldType::Editor && !BeginPIEHandle.IsValid())
	{
		BeginPIEHandle = FEditorDelegates::BeginPIE.AddUObject(this, &AOceanActor::OnBeginPIE);
	}
#endif
	PushConfig();
	EnsureSetup();
}

void AOceanActor::PreSave(FObjectPreSaveContext SaveContext)
{
	Super::PreSave(SaveContext);
	//The mesh is rebuilt from the settings on load, so keep its vertices (hundreds of MB) out of the level file
	if (Mesh && !IsTemplate())
	{
		Mesh->ClearAllMeshSections();
		bMeshDirty = true;
	}
}

#if WITH_EDITOR
void AOceanActor::OnBeginPIE(const bool bIsSimulating)
{
	if (Mesh)
	{
		Mesh->ClearAllMeshSections();
		bMeshDirty = true;
	}
}

void AOceanActor::PreEditChange(FEditPropertyChain& PropertyAboutToChange)
{
	const auto* Member = PropertyAboutToChange.GetActiveMemberNode();
	const FName MemberName = Member && Member->GetValue() ? Member->GetValue()->GetFName() : NAME_None;
	bEditingConfig = MemberName == GET_MEMBER_NAME_CHECKED(AOceanActor, Config)
		|| MemberName == GET_MEMBER_NAME_CHECKED(AOceanActor, Preset);
	UObject::PreEditChange(PropertyAboutToChange);
}

void AOceanActor::PreEditChange(FProperty* PropertyThatWillChange)
{
	if (bEditingConfig)
	{
		UObject::PreEditChange(PropertyThatWillChange);
		return;
	}
	Super::PreEditChange(PropertyThatWillChange);
}

void AOceanActor::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	if (bEditingConfig)
	{
		if (Event.ChangeType != EPropertyChangeType::Interactive)
		{
			bEditingConfig = false;
		}
		UObject::PostEditChangeProperty(Event);
		PushConfig();
		return;
	}
	Super::PostEditChangeProperty(Event);
	if (Event.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(AOceanActor, Config))
	{
		return;
	}
	bMeshDirty = true;
	bTextureBound = false;
	EnsureSetup();
}

void AOceanActor::RefreshFromPreset(const UOceanPreset* ChangedPreset)
{
	if (Preset && Preset == ChangedPreset)
	{
		PushConfig();
	}
}

void AOceanActor::SaveAsNewPreset()
{
	UDataAssetFactory* Factory = NewObject<UDataAssetFactory>();
	Factory->DataAssetClass = UOceanPreset::StaticClass();
	UObject* Asset = IAssetTools::Get().CreateAssetWithDialog(
		TEXT("DA_OceanPreset"), TEXT("/Game/SimBlank"), UOceanPreset::StaticClass(), Factory, NAME_None, false);
	if (UOceanPreset* NewPreset = Cast<UOceanPreset>(Asset))
	{
		NewPreset->Config = Config;
		NewPreset->MarkPackageDirty();
	}
}
#endif

void AOceanActor::ApplyMaterialParams()
{
	if (!MID)
	{
		return;
	}
	//Surface
	MID->SetScalarParameterValue(NormalStrengthParam, Config.NormalStrength);
	MID->SetScalarParameterValue(TEXT("DetailStrength"), Config.DetailStrength);
	MID->SetScalarParameterValue(TEXT("SlopeRoughness"), Config.SlopeRoughness);
	//Foam
	//Crests turn solid white slightly before they start leaving a foam trail
	MID->SetScalarParameterValue(TEXT("FoamThreshold"), Config.FFT.FoamThreshold + 0.08f);
	MID->SetScalarParameterValue(TEXT("FoamCoverage"), Config.FoamCoverage);
	MID->SetScalarParameterValue(TEXT("FoamSoftness"), Config.FoamSoftness);
	MID->SetScalarParameterValue(TEXT("FoamAmbient"), Config.FoamAmbient);
	MID->SetVectorParameterValue(TEXT("FoamCascadeWeights"), FLinearColor(Config.FoamCascadeWeights));
	MID->SetVectorParameterValue(TEXT("FoamColor"), Config.FoamColor);
	MID->SetScalarParameterValue(TEXT("FoamScale"), Config.FoamScale);
	MID->SetScalarParameterValue(TEXT("FoamClumping"), Config.FoamClumping);
	MID->SetScalarParameterValue(TEXT("FoamRelief"), Config.FoamRelief);
	MID->SetVectorParameterValue(TEXT("BubbleColor"), Config.BubbleColor);
	MID->SetVectorParameterValue(TEXT("BubbleFill"), Config.BubbleFill);
	//Water
	MID->SetVectorParameterValue(TEXT("Absorption"), Config.Absorption);
	MID->SetVectorParameterValue(TEXT("ScatterDeep"), Config.ScatterDeep);
	MID->SetVectorParameterValue(TEXT("ScatterCrest"), Config.ScatterCrest);
	MID->SetVectorParameterValue(TEXT("WaterFill"), Config.WaterFill);
	MID->SetVectorParameterValue(TEXT("CrestFill"), Config.CrestFill);
}

void AOceanActor::PushConfig()
{
	if (Preset)
	{
		Config = Preset->Config;
	}
	if (IsTemplate())
	{
		return;
	}
	if (UOceanStateSubsystem* Ocean = UOceanStateSubsystem::Get(this))
	{
		Ocean->ApplyConfig(Config, this);
	}
	ApplyMaterialParams();
}

void AOceanActor::BuildMesh()
{
	const int32 N = FMath::Max(16, GridResolution / 4 * 4);
	int32 Levels = FMath::Max(1, NumLevels);

	while (Levels > 1 && (1 << (Levels - 1)) > N)
	{
		Levels--;
	}

	InnerHalfSize = 0.5 * N * InnerSpacing;
	SnapStep = InnerSpacing * double(1 << (Levels - 1));
	TArray<FVector> Verts;
	TArray<int32> Tris;
	TArray<FVector> Normals;
	Verts.Reserve(Levels * (N + 1) * (N + 1));
	Normals.Reserve(Verts.Max());
	Tris.Reserve(Levels * N * N * 6);

	auto AddTri = [&](int32 A, int32 B, int32 C)
	{
		const FVector& PA = Verts[A];
		const FVector& PB = Verts[B];
		const FVector& PC = Verts[C];
		const double Z = (PB.X - PA.X) * (PC.Y - PA.Y) - (PB.Y - PA.Y) * (PC.X - PA.X);
		if (FMath::Abs(Z) < 1.0)
		{
			return;
		}
		if (Z > 0.0)
		{
			Swap(B, C);
		}
		Tris.Add(A);
		Tris.Add(B);
		Tris.Add(C);
	};
	TArray<int32> Index;
	double LastHalf = 0.0;
	for (int32 L = 0; L < Levels; L++)
	{
		const double S = InnerSpacing * double(1 << L);
		const double Half = 0.5 * N * S;
		const int32 HoleMin = N / 4;
		const int32 HoleMax = 3 * N / 4;
		const bool bOuterSeam = L < Levels - 1;
		LastHalf = Half;
		Index.Init(INDEX_NONE, (N + 1) * (N + 1));
		auto GetVertex = [&](int32 X, int32 Y) -> int32
		{
			int32& Slot = Index[Y * (N + 1) + X];
			if (Slot == INDEX_NONE)
			{
				int32 SX = X;
				int32 SY = Y;
				if (bOuterSeam)
				{
					if ((Y == 0 || Y == N) && (X & 1)) { SX = X - 1; }
					if ((X == 0 || X == N) && (Y & 1)) { SY = Y - 1; }
				}
				Slot = Verts.Add(FVector(-Half + SX * S, -Half + SY * S, 0.0));
				Normals.Add(FVector::UpVector);
			}
			return Slot;
		};
		for (int32 Y = 0; Y < N; Y++)
		{
			for (int32 X = 0; X < N; X++)
			{
				if (L > 0 && X >= HoleMin && X < HoleMax && Y >= HoleMin && Y < HoleMax)
				{
					continue;
				}
				const int32 V00 = GetVertex(X, Y);
				const int32 V10 = GetVertex(X + 1, Y);
				const int32 V01 = GetVertex(X, Y + 1);
				const int32 V11 = GetVertex(X + 1, Y + 1);
				AddTri(V00, V10, V01);
				AddTri(V10, V11, V01);
			}
		}
	}
	if (bHorizonSkirt && SkirtDistance > LastHalf)
	{
		TArray<int32> Perimeter;
		for (int32 X = 0; X < N; X++) { Perimeter.Add(Index[0 * (N + 1) + X]); }
		for (int32 Y = 0; Y < N; Y++) { Perimeter.Add(Index[Y * (N + 1) + N]); }
		for (int32 X = N; X > 0; X--) { Perimeter.Add(Index[N * (N + 1) + X]); }
		for (int32 Y = N; Y > 0; Y--) { Perimeter.Add(Index[Y * (N + 1) + 0]); }
		const double Scale = SkirtDistance / LastHalf;
		TArray<int32> Far;

		for (int32 Inner : Perimeter)
		{
			const FVector P = Verts[Inner];
			Far.Add(Verts.Add(FVector(P.X * Scale, P.Y * Scale, 0.0)));
			Normals.Add(FVector::UpVector);
		}
		for (int32 i = 0; i < Perimeter.Num(); i++)
		{
			const int32 j = (i + 1) % Perimeter.Num();
			AddTri(Perimeter[i], Perimeter[j], Far[j]);
			AddTri(Perimeter[i], Far[j], Far[i]);
		}
	}
	Verts.Add(FVector(0.0, 0.0, MaxWaveHeight));
	Normals.Add(FVector::UpVector);
	Verts.Add(FVector(0.0, 0.0, -MaxWaveHeight));
	Normals.Add(FVector::UpVector);
	Mesh->ClearAllMeshSections();
	Mesh->CreateMeshSection(0, Verts, Tris, Normals, {}, {}, {}, false);
	UE_LOG(LogOcean, Log, TEXT("Ocean mesh: %d levels, %d verts, %d tris, snap %.0fcm, extent %.0fm"),
	       Levels, Verts.Num(), Tris.Num() / 3, SnapStep, LastHalf / 100.0);
}
