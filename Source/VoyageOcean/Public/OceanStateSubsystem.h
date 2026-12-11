#pragma once
#include "OceanTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "WaveSpectrum.h"
#include "OceanStateSubsystem.generated.h"

class IOceanWaveQuery;
class FGerstnerWaveSet;
class UTexture2D;
class UTextureRenderTarget2D;
struct FOceanFFTData;

UCLASS()
class VOYAGEOCEAN_API UOceanStateSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UOceanStateSubsystem* Get(const UObject* WorldContext);
	
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual bool IsTickableInEditor() const override { return true; }
	
	const IOceanWaveQuery& GetWaveQuery() const { return *ActiveQuery; }
	void SetWaveQuery(TSharedPtr<IOceanWaveQuery> NewQuery);
	void RefreshFromSettings();
	static FName GetWaveTextureParameterName();
	
	UFUNCTION(BlueprintPure, Category = Ocean)
	UTexture2D* GetWaveTexture() const { return WaveTexture; }
	static FName GetFFTTestParameterName();
	UFUNCTION(BlueprintPure, Category = Ocean)
	UTextureRenderTarget2D* GetFFTTestTexture() const { return FFTTestTarget; }
	UFUNCTION(BlueprintCallable, Category = Ocean)
	void SetOceanTime(double NewTime) { OceanTime = NewTime; }
	UFUNCTION(BlueprintPure, Category = Ocean)
	double GetOceanTime() const { return OceanTime; }
	UFUNCTION(BlueprintPure, Category = Ocean)
	int32 GetSeed() const { return Seed; }
	UFUNCTION(BlueprintPure, Category = Ocean)
	double GetSeaLevel() const { return SeaLevel; }
	UFUNCTION(BlueprintPure, Category = Ocean)
	const FOceanSeaState& GetSeaState() const { return SeaState; }
	UFUNCTION(BlueprintPure, Category = Ocean)
	double GetWaterHeightAt(const FVector& WorldLocation) const;
	UFUNCTION(BlueprintCallable, Category = Ocean)
	void SetSeaState(const FOceanSeaState& NewSeaState);
	const FWaveSpectrumInfo& GetSpectrumInfo() const { return SpectrumInfo; }
	const FOceanFFTData* GetFFTData() const { return FFTData.Get(); }
private:
	void EnsureWaveTextures();
	void UploadWaveTexture();
	void EnsureFTTTestTarget();
	void DispatchFFTTest();
	void RebuildWaves();
	void DrawDebugStats() const;
	void DrawDebugSurface() const;
#if WITH_EDITOR
	void HandleSettingsChanged(UObject* Settings, struct FPropertyChangedEvent& Event);
	FDelegateHandle SettingsChangedHandle;
#endif
	
	TSharedPtr<FGerstnerWaveSet> GerstnerWaves;
	TSharedPtr<const FOceanFFTData> FFTData;
	FWaveSpectrumInfo SpectrumInfo;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> WaveTexture;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> FFTTestTarget;
	TArray<FLinearColor> GPUTexels;
	int32 GPUWaveCount = 0;
	double OceanTime = 0.0;
	int32 Seed = 0;
	double SeaLevel = 0.0;
	UPROPERTY()
	FOceanSeaState SeaState;
	TSharedPtr<IOceanWaveQuery> FlatQuery;
	TSharedPtr<IOceanWaveQuery> ActiveQuery;
};
