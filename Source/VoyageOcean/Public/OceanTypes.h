#pragma once
#include "CoreMinimal.h"
#include "OceanTypes.generated.h"

USTRUCT(BlueprintType)
struct VOYAGEOCEAN_API FOceanSeaState
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean", meta = (ClampMin = "0", Units = "MetersPerSecond"))
	float WindSpeed = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean", meta = (Units = "Degrees"))
	float WindDirection = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean", meta = (ClampMin = "1", Units = "Kilometers"))
	float Fetch = 100.f;
};

USTRUCT(BlueprintType)
struct VOYAGEOCEAN_API FOceanSpectrumSettings
{
	GENERATED_BODY()
	
	//Number of Gerstner waves generated from the spectrum
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spectrum", meta = (ClampMin = "4", ClampMax = "64"))
	int32 WaveCount = 48;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spectrum", meta = (ClampMin = "1", ClampMax = "7"))
	float PeakEnhancement = 3.3f;
	// Multiplier on the directional spreading exponent. >1 = waves more aligned with the wind, <1 = more confused sea.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spectrum", meta = (ClampMin = "0.1", ClampMax = "4"))
	float SpreadingScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spectrum", meta = (ClampMin = "50", Units = "Centimeters"))
	float MinWaveLength = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spectrum", meta = (ClampMin = "2", ClampMax = "20"))
	float MaxFrequencyRatio = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spectrum", meta = (ClampMin = "0", ClampMax = "1"))
	float Choppiness = 0.6f;
};

//A point on the ocean surface. Used for buoyancy calculations.
struct FOceanSurfaceSample
{
	double Height = 0.0;
	FVector Normal = FVector::UpVector;
};

USTRUCT(BlueprintType)
struct VOYAGEOCEAN_API FOceanGerstnerWave
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Wave, meta = (ClampMin = "10", Units = "Centimeters"))
	float WaveLength = 6000.f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Wave, meta = (ClampMin = "10", Units = "Centimeters"))
	float Amplitude = 100.f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Wave, meta = (Units = "Degrees"))
	float DirectionDegrees = 0.f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Wave, meta = (ClampMin = "0", ClampMax = "1"))
	float Steepness = 0.5f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Wave, meta = (Units = "Degrees"))
	float PhaseDegrees = 0.f;
};
