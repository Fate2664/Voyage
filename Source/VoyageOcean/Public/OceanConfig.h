#pragma once
#include "CoreMinimal.h"
#include "OceanTypes.h"
#include "OceanConfig.generated.h"


USTRUCT(BlueprintType)
struct VOYAGEOCEAN_API FOceanConfig
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Waves")
	FOceanSpectrumSettings Spectrum;
	//How fast the waves travel. 1 = real speed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Waves", meta = (ClampMin = "0", ClampMax = "4", UIMax = "2"))
	float WaveSpeed = 1.f;
	//Strength of the wave normal.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Waves", meta = (ClampMin = "0", ClampMax = "4"))
	float NormalStrength = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean")
	int32 Seed = 1337;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean", meta = (Units = "Centimeters"))
	double SeaLevel = 0.0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean")
	FOceanSeaState InitialSeaState;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|FFT")
	FOceanFFTSettings FFT;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Waves", meta = (ClampMin = "1", ClampMax = "8"))
	int32 HeightQueryIterations = 4;
	//How much of the crests the foam covers
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Foam", meta = (ClampMin = "0", ClampMax = "4"))
	float FoamCoverage = 2.f;
	//Width of the soft edge around foam patches
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ocean|Foam", meta = (ClampMin = "0.05", ClampMax = "1"))
	float FoamSoftness = 0.25f;
	//Foam from the large (X), medium (Y), and small (Z) waves
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Foam")
	FVector FoamCascadeWeights = FVector(1.0, 0.45, 0.0);
	//Foam Color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Foam", meta = (HideAlphaChannel))
	FLinearColor FoamColor = FLinearColor(0.8f, 0.82f, 0.85f, 0.f);
	//Foam brightness in ambient light
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Foam", meta = (ClampMin = "0", UIMax = "2000"))
	float FoamAmbient = 350.f;
	//Size of the foam web pattern. Smaller = finer threads and holes
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Foam", meta = (ClampMin = "1", UIMin = "5", UIMax = "80", Units = "Meters"))
	float FoamScale = 22.f;
	//How much foam gathers into thick ropes and clumps, with thin threads between. 0 = even everywhere
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Foam", meta = (ClampMin = "0", ClampMax = "2"))
	float FoamClumping = 1.f;
	//How thick and bumpy the foam looks. 0 = flat
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Foam", meta = (ClampMin = "0", UIMax = "2"))
	float FoamRelief = 0.6f;
	//Sunlight and skylight scattered by the bubbles under the foam
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Foam", meta = (HideAlphaChannel))
	FLinearColor BubbleColor = FLinearColor(0.05f, 0.3f, 0.32f, 0.f);
	//Fill light in the bubbly water under the foam. This is most of the turquoise in a dark storm
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Foam", meta = (HideAlphaChannel))
	FLinearColor BubbleFill = FLinearColor(9.f, 66.f, 76.f, 0.f);
	//How quickly water absorbs each color. Higher red = bluer water
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Water", meta = (HideAlphaChannel))
	FLinearColor Absorption = FLinearColor(0.35f, 0.07f, 0.025f, 0.0);
	//Light scattered by deep water
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Water", meta = (HideAlphaChannel))
	FLinearColor ScatterDeep = FLinearColor(0.004f, 0.012f, 0.03f, 0.f);
	//Light scattered by crests
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Water", meta = (HideAlphaChannel))
	FLinearColor ScatterCrest = FLinearColor(0.01f, 0.05f, 0.1f, 0.f);
	//Fill light in the water body. 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Water", meta = (HideAlphaChannel))
	FLinearColor WaterFill = FLinearColor(3.f, 9.f, 26.f, 0.f);
	//Fill light in the crests.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Water", meta = (HideAlphaChannel))
	FLinearColor CrestFill = FLinearColor(6.f, 24.f, 60.f, 0.f);
	//Strength of the small ripples
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Surface", meta = (ClampMin = "0", ClampMax = "4"))
	float DetailStrength = 2.f;
	//Roughness added where distant waves are too small to draw
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean|Surface", meta = (ClampMin = "0", ClampMax = "2"))
	float SlopeRoughness = 0.5f;
};
