#pragma once
#include "CoreMinimal.h"
#include "OceanTypes.h"
#include "OceanConfig.generated.h"

USTRUCT(BlueprintType)
struct VOYAGEOCEAN_API FOceanConfig
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean")
	int32 Seed = 1337;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean", meta = (Units = "Centimeters"))
	double SeaLevel = 0.0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean")
	FOceanSeaState InitialSeaState;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Waves")
	bool bUseTestWaves = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Waves", meta = (EditCondition = "bUseTestWaves"))
	FOceanSpectrumSettings Spectrum;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Waves")
	TArray<FOceanGerstnerWave> TestWaves;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Waves", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MaxSteepnessSum = 0.9f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Waves", meta = (ClampMin = "1", ClampMax = "8"))
	int32 HeightQueryIterations = 4;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|FFT")
	bool bUseFFT = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|FFT", meta = (EditCondition = "bUseFFT"))
	FOceanFFTSettings FFT;
};
