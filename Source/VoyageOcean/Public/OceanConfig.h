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
	FOceanSpectrumSettings Spectrum;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|FFT")
	FOceanFFTSettings FFT;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Waves", meta = (ClampMin = "1", ClampMax = "8"))
	int32 HeightQueryIterations = 4;
};
