#pragma once
#include "CoreMinimal.h"
#include "IOceanWaveQuery.h"
#include "OceanTypes.h"

struct FOceanGerstnerWave;

class VOYAGEOCEAN_API FGerstnerWaveSet final : public IOceanWaveQuery
{
public:
	FGerstnerWaveSet(TConstArrayView<FOceanGerstnerWave> InWaves, double InSeaLevel, int32 InHeightIterations,
	                 double InMaxSteepnessSum);
	
	static TArray<FOceanGerstnerWave> MakeTestWaves();
	
	virtual FVector GetDisplacement(const FVector2D& RestXY, double Time) const override;
	virtual double GetHeight(const FVector2D& WorldXY, double Time) const override;
	virtual FVector GetNormal(const FVector2D& WorldXY, double Time) const override;
	virtual void SampleSurface(TConstArrayView<FVector2D> WorldXY, double Time, TArrayView<FOceanSurfaceSample> OutSamples) const override;
	
	FVector2D FindRestPosition(const FVector2D& WorldXY, double Time) const;
	int32 Num() const { return Waves.Num(); }
	double GetSteepnessSum() const { return SteepnessSum; }
	static constexpr int32 MaxGPUWaves = 64;
	
	//Packs this frame's waves for the material. Row0 = (Dir.X, Dir.Y, K, Omega),
	//Row1 = (Amplitude, QA, Phase, 0). 
	int32 WriteGPUTexels(double Time, TArrayView<FLinearColor> Row0, TArrayView<FLinearColor> Row1) const; 
	
private:
	struct FWaveRuntime
	{
		FVector2D Dir;		//unit direction of travel
		double K;			//wavenumber
		double Omega;		//angular frequency
		double Amplitude;	//vertical
		double QA;			//horizontal amplitude = Q * A
		double Phase;
	};
	using FPhaseArray = TArray<double, TInlineAllocator<256>>;
	FPhaseArray GetPhases(double Time) const;
	FVector2D FindRestPosition(const FVector2D& WorldXY, const FPhaseArray& Phases) const;
	void Evaluate(const FVector2D& RestXY, const FPhaseArray& Phases, FVector& OutDisplacement, FVector* OutNormal) const;
	TArray<FWaveRuntime> Waves;
	double SeaLevel;
	int32 HeightIterations = 4;
	double SteepnessSum = 0.0;
};
