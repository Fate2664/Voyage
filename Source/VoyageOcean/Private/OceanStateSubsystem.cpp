#include "OceanStateSubsystem.h"
#include "IOceanWaveQuery.h"
#include "OceanDebug.h"
#include "OceanSettings.h"
#include "VoyageOcean.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GerstnerWaveSet.h"
#include "DrawDebugHelpers.h"
#include "OceanFFTRenderer.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Texture2D.h"
#include "RHI.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/App.h"
#include "UObject/Package.h"
#include "OceanFFTSpectrum.h"
#include "Engine/TextureRenderTarget2D.h"
#include "TextureResource.h"
#include "RenderGraphBuilder.h"
#include "PooledRenderTarget.h"
#include "RenderingThread.h"
#include "OceanFFTSpectrum.h"

static_assert(
	FOceanFFTRenderer::Size == FOceanFFTData::Size && FOceanFFTRenderer::NumCascades == FOceanFFTData::NumCascades,
	"CPU spectrum and GPU renderer disagree on FFT size");

void UOceanStateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	OceanTime = 0.0;
	EnsureWaveTextures();
	EnsureFFTTargets();
	RefreshFromSettings();
#if WITH_EDITOR
	SettingsChangedHandle = GetMutableDefault<UOceanSettings>()->OnSettingChanged().AddUObject(
		this, &UOceanStateSubsystem::HandleSettingsChanged);
#endif
}

void UOceanStateSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (OceanDebug::CVarPaused.GetValueOnGameThread() == 0)
	{
		OceanTime += static_cast<double>(DeltaTime) * OceanDebug::CVarTimeScale.GetValueOnGameThread();
	}
	UploadWaveTexture();
	DispatchFFT();
#if !UE_BUILD_SHIPPING
	DrawDebugStats();
	DrawDebugSurface();
#endif
}

void UOceanStateSubsystem::RefreshFromSettings()
{
	const UOceanSettings* Settings = GetDefault<UOceanSettings>();
	Seed = Settings->Seed;
	SeaLevel = Settings->SeaLevel;
	SeaState = Settings->InitialSeaState;
	FlatQuery = MakeShared<FFlatOceanWaveQuery>(SeaLevel);
	RebuildWaves();
}

void UOceanStateSubsystem::RebuildWaves()
{
	const UOceanSettings* Settings = GetDefault<UOceanSettings>();
	SpectrumInfo = FWaveSpectrumInfo();
	FFTData.Reset();
	TArray<FOceanGerstnerWave> Source;
	double MaxSteepness = Settings->MaxSteepnessSum;
	if (Settings->bUseTestWaves)
	{
		Source = Settings->TestWaves.Num() > 0 ? Settings->TestWaves : FGerstnerWaveSet::MakeTestWaves();
	}
	else
	{
		Source = FWaveSpectrum(SeaState, Settings->Spectrum).GenerateWaves(Seed, &SpectrumInfo);
		if (Settings->bUseFFT)
		{
			FFTData = MakeShared<FOceanFFTData>(
				FOceanFFTSpectrum::Build(SeaState, Settings->Spectrum, Settings->FFT, Seed));
			FOceanFFTSpectrum::LogSummary(*FFTData, SpectrumInfo.SignificantHeight);
			UploadFTTSpectrum();
			if (FFTData->PhysicsWaves.Num() > 0)
			{
				Source = FFTData->PhysicsWaves;
				MaxSteepness = TNumericLimits<double>::Max();
			}
		}
	}
	if (Source.Num() > 0)
	{
		GerstnerWaves = MakeShared<FGerstnerWaveSet>(Source, SeaLevel, Settings->HeightQueryIterations, MaxSteepness);
	}
	else
	{
		GerstnerWaves = nullptr;
	}
	CrestShape = FOceanCrestShape();
	if (FFTData && GerstnerWaves && Settings->FFT.CrestSharpening > 0.f)
	{
		CrestShape.Strength = Settings->FFT.CrestSharpening;
		CrestShape.Hs = FFTData->SignificantHeight;
		SetWaveQuery(MakeShared<FCrestSharpenedWaveQuery>(GerstnerWaves.ToSharedRef(), SeaLevel, CrestShape));
	}
	else
	{
		SetWaveQuery(GerstnerWaves);
	}
	UE_LOG(LogOcean, Log,
	       TEXT(
		       "Ocean waves: %s  seed=%d  wind=%.1fm/s @ %.0fdeg  fetch=%.0fkm  waves=%d  sum(QkA)=%.2f  Hs=%.2fm  Tp=%.1fs  Lp=%.0fm"
	       ),
	       Settings->bUseTestWaves ? TEXT("TEST") : TEXT("JONSWAP"), Seed,
	       SeaState.WindSpeed, SeaState.WindDirection, SeaState.Fetch,
	       GerstnerWaves ? GerstnerWaves->Num() : 0,
	       GerstnerWaves ? GerstnerWaves->GetSteepnessSum() : 0.0,
	       SpectrumInfo.SignificantHeight / 100.0, SpectrumInfo.PeakPeriod, SpectrumInfo.PeakWavelength / 100.0);
	UploadWaveTexture();
}

#pragma region FFT

namespace
{
	UTextureRenderTarget2D* MakeFFTTarget(UObject* Outer, const FString& Name, ETextureRenderTargetFormat Format)
	{
		UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>(Outer, *Name, RF_Transient);
		Target->RenderTargetFormat = Format;
		Target->bSupportsUAV = true;
		Target->bAutoGenerateMips = true;
		Target->MipsSamplerFilter = TF_Bilinear;
		Target->MipsAddressU = TA_Wrap;
		Target->MipsAddressV = TA_Wrap;
		Target->AddressX = TA_Wrap;
		Target->AddressY = TA_Wrap;
		Target->Filter = TF_Trilinear;
		Target->ClearColor = FLinearColor::Transparent;
		Target->InitAutoFormat(FOceanFFTRenderer::Size, FOceanFFTRenderer::Size);
		Target->UpdateResourceImmediate(true);
		return Target;
	}
}

UTextureRenderTarget2D* UOceanStateSubsystem::GetFFTDisplacement(int32 Cascade) const
{
	return FFTDisplacement.IsValidIndex(Cascade) ? FFTDisplacement[Cascade].Get() : nullptr;
}

UTextureRenderTarget2D* UOceanStateSubsystem::GetFFTDerivatives(int32 Cascade) const
{
	return FFTDerivatives.IsValidIndex(Cascade) ? FFTDerivatives[Cascade].Get() : nullptr;
}

void UOceanStateSubsystem::EnsureFFTTargets()
{
	if (FFTRenderer || !FApp::CanEverRender())
	{
		return;
	}
	FFTRenderer = MakeShared<FOceanFFTRenderer>();
	for (int32 C = 0; C < FOceanFFTRenderer::NumCascades; C++)
	{
		FFTDisplacement.Add(MakeFFTTarget(this, FString::Printf(TEXT("OceanFFTDisp%d"), C), RTF_RGBA32f));
		FFTDerivatives.Add(MakeFFTTarget(this, FString::Printf(TEXT("OceanFFTDeriv%d"), C), RTF_RGBA32f));
	}
}

void UOceanStateSubsystem::UploadFTTSpectrum()
{
	if (!FFTRenderer || !FFTData)
	{
		return;
	}
	ENQUEUE_RENDER_COMMAND(OceanFFTUpload)(
		[Renderer = FFTRenderer, Data = FFTData](FRHICommandListImmediate& RHICmdList)
		{
			FRDGBuilder GraphBulder(RHICmdList, RDG_EVENT_NAME("OceanFFTUpload"));
			Renderer->SetSpectrum(GraphBulder, Data->H0, Data->Omega);
			GraphBulder.Execute();
		});
}

void UOceanStateSubsystem::DispatchFFT()
{
	if (!FFTRenderer || !FFTData || FFTDisplacement.Num() != FOceanFFTRenderer::NumCascades)
	{
		return;
	}

	FOceanFFTFrame Frame;
	Frame.Time = float(FMath::Fmod(OceanTime, FOceanFFTData::LoopPeriod));
	const double FoamDt = FMath::Clamp(OceanTime - LastFFTTime, 0.0, 0.25);
	LastFFTTime = OceanTime;
	const FOceanFFTSettings& FFTSettings = GetDefault<UOceanSettings>()->FFT;
	Frame.FoamParams = FVector4f(FFTSettings.FoamThreshold, FFTSettings.FoamGain,
	                             float(FMath::Exp(-FoamDt / FMath::Max(double(FFTSettings.FoamLifetime), 0.01))), 0.f);
	TArray<FTextureRenderTargetResource*, TInlineAllocator<6>> Resources;
	for (int32 C = 0; C < FOceanFFTRenderer::NumCascades; C++)
	{
		Frame.TileSizes[C] = float(FFTData->Cascades[C].TileSize);
		Frame.Choppiness[C] = FFTData->Cascades[C].Choppiness;
		Resources.Add(FFTDisplacement[C] ? FFTDisplacement[C]->GameThread_GetRenderTargetResource() : nullptr);
	}
	for (int32 C = 0; C < FOceanFFTRenderer::NumCascades; C++)
	{
		Resources.Add(FFTDerivatives[C] ? FFTDerivatives[C]->GameThread_GetRenderTargetResource() : nullptr);
	}
	if (Resources.Contains(nullptr))
	{
		return;
	}
	ENQUEUE_RENDER_COMMAND(OceanFFT)([Renderer = FFTRenderer, Frame, Resources](FRHICommandListImmediate& RHICmdList)
	{
		FRHITexture* RHITextures[6];
		for (int32 i = 0; i < 6; i++)
		{
			RHITextures[i] = Resources[i]->GetRenderTargetTexture().GetReference();
			if (!RHITextures[i])
			{
				return;
			}
		}
		FRDGBuilder GraphBuilder(RHICmdList, RDG_EVENT_NAME("OceanFFT"));
		FRDGTextureRef Textures[6];
		for (int32 i = 0; i < 6; i++)
		{
			Textures[i] = GraphBuilder.RegisterExternalTexture(
				CreateRenderTarget(RHITextures[i], TEXT("OceanFFT.Target")));
		}
		Renderer->AddPasses(GraphBuilder, Frame, MakeArrayView(Textures, 3), MakeArrayView(Textures + 3, 3));
		GraphBuilder.Execute();
	});
}

#pragma endregion

#pragma region Wave Texture

FName UOceanStateSubsystem::GetWaveTextureParameterName()
{
	static const FName Name(TEXT("OceanWaveData"));
	return Name;
}

void UOceanStateSubsystem::EnsureWaveTextures()
{
	if (WaveTexture || !FApp::CanEverRender())
		return;

	constexpr int32 W = FGerstnerWaveSet::MaxGPUWaves;
	const FName TexName = MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("OceanWaveData"));

	WaveTexture = UTexture2D::CreateTransient(W, 2, PF_A32B32G32R32F, TexName);
	WaveTexture->Filter = TF_Nearest;
	WaveTexture->SRGB = false;
	WaveTexture->AddressX = TA_Clamp;
	WaveTexture->AddressY = TA_Clamp;
	WaveTexture->NeverStream = true;
	WaveTexture->UpdateResource();
	GPUTexels.SetNumZeroed(W * 2);
}

void UOceanStateSubsystem::UploadWaveTexture()
{
	if (!WaveTexture)
		return;

	constexpr int32 W = FGerstnerWaveSet::MaxGPUWaves;
	TArrayView<FLinearColor> Row0(GPUTexels.GetData(), W);
	TArrayView<FLinearColor> Row1(GPUTexels.GetData() + W, W);

	if (GerstnerWaves && ActiveQuery.Get() == GerstnerWaves.Get())
	{
		GPUWaveCount = GerstnerWaves->WriteGPUTexels(OceanTime, Row0, Row1);
	}
	else
	{
		FMemory::Memzero(GPUTexels.GetData(), GPUTexels.Num() * sizeof(FLinearColor));
		GPUWaveCount = 0;
	}

	const uint32 Bytes = GPUTexels.Num() * sizeof(FLinearColor);
	uint8* Copy = static_cast<uint8*>(FMemory::Malloc(Bytes));
	FMemory::Memcpy(Copy, GPUTexels.GetData(), Bytes);
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, W, 2);
	WaveTexture->UpdateTextureRegions(0, 1, Region, W * sizeof(FLinearColor), sizeof(FLinearColor), Copy,
	                                  [](uint8* SrcData, const FUpdateTextureRegion2D* Regions)
	                                  {
		                                  FMemory::Free(SrcData);
		                                  delete Regions;
	                                  });
}

#pragma endregion

#pragma region Helper Methods

UOceanStateSubsystem* UOceanStateSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UOceanStateSubsystem>() : nullptr;
}

void UOceanStateSubsystem::SetWaveQuery(TSharedPtr<IOceanWaveQuery> NewQuery)
{
	ActiveQuery = NewQuery.IsValid() ? NewQuery : FlatQuery;
}

double UOceanStateSubsystem::GetWaterHeightAt(const FVector& WorldLocation) const
{
	return ActiveQuery->GetHeight(FVector2D(WorldLocation.X, WorldLocation.Y), OceanTime);
}

void UOceanStateSubsystem::SetSeaState(const FOceanSeaState& NewSeaState)
{
	SeaState = NewSeaState;
	RebuildWaves();
}

#if WITH_EDITOR
void UOceanStateSubsystem::HandleSettingsChanged(UObject*, FPropertyChangedEvent&)
{
	RefreshFromSettings();
}
#endif


TStatId UOceanStateSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOceanStateSubsystem, STATGROUP_Tickables);
}

bool UOceanStateSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::Editor;
}
#pragma endregion

#pragma region Drawing Debug

void UOceanStateSubsystem::DrawDebugStats() const
{
	if (!GEngine || OceanDebug::CVarShowStats.GetValueOnGameThread() == 0)
	{
		return;
	}
	constexpr int32 StatsKey = 0x0CEA0001; // fixed key: the line is replaced each frame instead of stacking
	const double TestHeight = ActiveQuery->GetHeight(FVector2D::ZeroVector, OceanTime);
	GEngine->AddOnScreenDebugMessage(StatsKey, 0.f, FColor::Cyan,
	                                 FString::Printf(
		                                 TEXT(
			                                 "Ocean  t=%.2fs  x%.2f%s  seed=%d  wind=%.1fm/s @ %.0fdeg  fetch=%.0fkm  H(0,0)=%.1fcm"),
		                                 OceanTime,
		                                 OceanDebug::CVarTimeScale.GetValueOnGameThread(),
		                                 OceanDebug::CVarPaused.GetValueOnGameThread() ? TEXT(" PAUSED") : TEXT(""),
		                                 Seed, SeaState.WindSpeed, SeaState.WindDirection, SeaState.Fetch, TestHeight));
	GEngine->AddOnScreenDebugMessage(StatsKey + 1, 0.f, FColor::Cyan,
	                                 FString::Printf(
		                                 TEXT("Waves=%d  sum(QkA)=%.2f  Hs=%.2fm  Tp=%.1fs  Lp=%.0fm  (%s)"),
		                                 GerstnerWaves ? GerstnerWaves->Num() : 0,
		                                 GerstnerWaves ? GerstnerWaves->GetSteepnessSum() : 0.0,
		                                 SpectrumInfo.SignificantHeight / 100.0, SpectrumInfo.PeakPeriod,
		                                 SpectrumInfo.PeakWavelength / 100.0,
		                                 !GerstnerWaves
			                                 ? TEXT("Flat")
			                                 : SpectrumInfo.WaveCount > 0
			                                 ? TEXT("JONSWAP")
			                                 : TEXT("Test")));
}

void UOceanStateSubsystem::DrawDebugSurface() const
{
#if ENABLE_DRAW_DEBUG
	const int32 Mode = OceanDebug::CVarDrawSurface.GetValueOnGameThread();
	UWorld* World = GetWorld();
	if (Mode <= 0 || !World)
	{
		return;
	}
	const double Spacing = FMath::Max(10.0, static_cast<double>(OceanDebug::CVarDrawSpacing.GetValueOnGameThread()));
	const int32 HalfCount = FMath::Clamp(FMath::FloorToInt(OceanDebug::CVarDrawExtent.GetValueOnGameThread() / Spacing),
	                                     1, 100);
	const int32 Count = HalfCount * 2 + 1;
	FVector Centre = FVector::ZeroVector;
	if (const APlayerController* PC = World->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			Centre = PC->PlayerCameraManager->GetCameraLocation();
		}
	}
	const FVector2D Origin(FMath::GridSnap(Centre.X, Spacing) - HalfCount * Spacing,
	                       FMath::GridSnap(Centre.Y, Spacing) - HalfCount * Spacing);
	const IOceanWaveQuery& Query = *ActiveQuery;

	TArray<FVector> Points;
	Points.SetNumUninitialized(Count * Count);
	for (int32 Y = 0; Y < Count; Y++)
	{
		for (int32 X = 0; X < Count; X++)
		{
			const FVector2D Rest = Origin + FVector2D(X * Spacing, Y * Spacing);
			Points[Y * Count + X] = FVector(Rest, SeaLevel) + Query.GetDisplacement(Rest, OceanTime);
		}
	}
	const FColor MeshColor(0, 140, 255);
	for (int32 Y = 0; Y < Count; Y++)
	{
		for (int32 X = 0; X < Count; X++)
		{
			const FVector& P = Points[Y * Count + X];
			if (X + 1 < Count) DrawDebugLine(World, P, Points[Y * Count + X + 1], MeshColor, false, -1.f, 0, 1.5f);
			if (Y + 1 < Count) DrawDebugLine(World, P, Points[(Y + 1) * Count + X], MeshColor, false, -1.f, 0, 1.5f);
		}
	}
	if (Mode >= 2)
	{
		constexpr int32 ProbeStep = 4;
		for (int32 Y = 0; Y < Count; Y += ProbeStep)
		{
			for (int32 X = 0; X < Count; X += ProbeStep)
			{
				const FVector2D XY = Origin + FVector2D((X + 0.5) * Spacing, (Y + 0.5) * Spacing);
				const FVector P(XY, Query.GetHeight(XY, OceanTime));
				const FVector N = Query.GetNormal(XY, OceanTime);
				DrawDebugPoint(World, P, 8.f, FColor::Yellow, false, -1.f);
				DrawDebugLine(World, P, P + N * Spacing * 0.7f, FColor::Green, false, -1.f, 0, 1.f);
			}
		}
	}
#endif
}

static FAutoConsoleCommandWithWorldAndArgs GOceanSetWindCommand(
	TEXT("ocean.SetWind"),
	TEXT("ocean.SetWind <speed m/s> [direction deg] [fetch km]  - regenerate waves from the spectrum."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
	{
		UOceanStateSubsystem* Ocean = World ? World->GetSubsystem<UOceanStateSubsystem>() : nullptr;
		if (!Ocean || Args.Num() == 0)
		{
			return;
		}
		FOceanSeaState State = Ocean->GetSeaState();
		State.WindSpeed = FCString::Atof(*Args[0]);
		if (Args.Num() > 1) { State.WindDirection = FCString::Atof(*Args[1]); }
		if (Args.Num() > 2) { State.Fetch = FCString::Atof(*Args[2]); }
		Ocean->SetSeaState(State);
	}));


#pragma endregion

void UOceanStateSubsystem::Deinitialize()
{
#if WITH_EDITOR
	GetMutableDefault<UOceanSettings>()->OnSettingChanged().Remove(SettingsChangedHandle);
#endif
	ActiveQuery.Reset();
	GerstnerWaves.Reset();
	FlatQuery.Reset();
	FFTData.Reset();
	WaveTexture = nullptr;
	if (FFTRenderer)
	{
		ENQUEUE_RENDER_COMMAND(OceanFFTRelease)([Renderer = MoveTemp(FFTRenderer)](FRHICommandListImmediate&) mutable
		{
			Renderer.Reset();
		});
	}
	FFTDisplacement.Empty();
	FFTDerivatives.Empty();

	Super::Deinitialize();
}
