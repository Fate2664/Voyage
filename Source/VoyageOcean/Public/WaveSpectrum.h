#pragma once
#include "CoreMinimal.h"
#include "OceanTypes.h"

class VOYAGEOCEAN_API FWaveSpectrum
{
	public:
	FWaveSpectrum(const FOceanSeaState& InSeaState, const FOceanSpectrumSettings& InSettings);
	double Evaluate(double Omega) const;
	double SpreadingExponent(double Omega) const;
	double GetPeakOmega() const { return OmegaP; }
private:
	FOceanSeaState SeaState;
	FOceanSpectrumSettings Settings;
	double U = 0.0;		//Wind speed
	double F = 0.0;		//fetch
	double OmegaP = 0.0;	//Peak angular frequency
	double Alpha = 0.0;		//Phillips constant
};