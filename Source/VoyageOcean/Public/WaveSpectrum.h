#pragma once
#include "CoreMinimal.h"
#include "OceanTypes.h"

struct VOYAGEOCEAN_API FWaveSpectrumInfo
{
	double PeakPeriod = 0.0;
	double PeakWavelength = 0.0;
	double SignificantHeight = 0.0;
	double Alpha = 0.0;
	int32 WaveCount = 0;
};

class VOYAGEOCEAN_API FWaveSpectrum
{
	public:
	FWaveSpectrum(const FOceanSeaState& InSeaState, const FOceanSpectrumSettings& InSettings);
	double Evaluate(double Omega) const;
	double SpreadingExponent(double Omega) const;
	TArray<FOceanGerstnerWave> GenerateWaves(int32 Seed, FWaveSpectrumInfo* OutInfo = nullptr) const;
	double GetPeakOmega() const { return OmegaP; }
private:
	static double SampleSpreadAngle(double U01, double S);
	FOceanSeaState SeaState;
	FOceanSpectrumSettings Settings;
	double U = 0.0;		//Wind speed
	double F = 0.0;		//fetch
	double OmegaP = 0.0;	//Peak angular frequency
	double Alpha = 0.0;		//Phillips constant
};