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
	// JONSWAP peak sharpness: higher = energy concentrated around the peak wavelength
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spectrum", meta = (ClampMin = "1", ClampMax = "7"))
	float PeakEnhancement = 3.3f;
	// Multiplier on the directional spreading exponent. >1 = waves more aligned with the wind, <1 = more confused sea.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spectrum", meta = (ClampMin = "0.1", ClampMax = "4"))
	float SpreadingScale = 1.f;
};

//Texture size of each FFT cascade
UENUM(BlueprintType)
enum class EOceanFFTResolution : uint8
{
	Standard UMETA(DisplayName = "256 (standard)"),
	High UMETA(DisplayName = "512 (high, about 4x the GPU cost)")
};

USTRUCT(BlueprintType)
struct VOYAGEOCEAN_API FOceanFFTSettings
{
	GENERATED_BODY()
	//Tile size of each FFT cascade 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT", meta = (ClampMin = "100", Units = "Meters"))
	float Cascade0Size = 1500.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT", meta = (ClampMin = "10", Units = "Meters"))
	float Cascade1Size = 233.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT", meta = (ClampMin = "1", Units = "Meters"))
	float Cascade2Size = 37.f;
	//Higher keeps shorter waves, so the surface looks sharper up close
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT")
	EOceanFFTResolution Resolution = EOceanFFTResolution::Standard;
	//Shortest wave each cascade keeps, in texels. Lower = finer ripples, but below about 4 they turn blocky
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT", meta = (ClampMin = "3", ClampMax = "16"))
	float MinTexelsPerWave = 8.f;
	//Horizontal Displacement
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT", meta = (ClampMin = "0", ClampMax = "4"))
	float Choppiness = 1.5f;
	//Multiplies wave height without changing wavelength. 1 = realistic
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT", meta = (ClampMin = "0", ClampMax = "6"))
	float AmplitudeScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT", meta = (ClampMin = "0.05", ClampMax = "1"))
	float FoldLimit = 0.3f;
	//Option to rescale each cascade so the waves match the wind speed
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT")
	bool bMatchSpectrumEnergy = true;
	//How many of the large waves the buoyancy uses. More = closer to the visible surface
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT", meta = (ClampMin = "16", ClampMax = "1024"))
	int32 PhysicsWaveCount = 256;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT|Foam", meta = (ClampMin = "0", ClampMax = "1"))
	float FoamThreshold = 0.5f;
	//How quickly new foam reaches full strength past the threshold
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT|Foam", meta = (ClampMin = "0.1", ClampMax = "20"))
	float FoamGain = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT|Foam", meta = (ClampMin = "0.1", ClampMax = "30", Units = "Seconds"))
	float FoamLifetime = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFT", meta = (ClampMin = "0", ClampMax = "2"))
	float CrestSharpening = 0.f;

	int32 GetSize() const { return Resolution == EOceanFFTResolution::High ? 512 : 256; }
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
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Wave, meta = (ClampMin = "0"))
	float AngularFrequency = 0.f;
};
