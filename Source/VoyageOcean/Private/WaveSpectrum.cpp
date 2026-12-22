#include "WaveSpectrum.h"
#include "Math/RandomStream.h"

namespace
{
	constexpr double G = 9.81;
}

FWaveSpectrum::FWaveSpectrum(const FOceanSeaState& InSeaState, const FOceanSpectrumSettings& InSettings)
	: SeaState(InSeaState), Settings(InSettings)
{
	U = FMath::Max(0.5, double(SeaState.WindSpeed));
	F = FMath::Max(1000.0, double(SeaState.Fetch) * 1000.0);
	OmegaP = 22.0 * FMath::Pow(G * G / (U * F), 1.0 / 3.0);
	OmegaP = FMath::Max(OmegaP, 0.855 * G / U);
	Alpha = 0.076 * FMath::Pow(U * U / (F * G), 0.22);
	Alpha = FMath::Max(Alpha, 0.0081);
}

double FWaveSpectrum::Evaluate(double Omega) const
{
	if (Omega <= 0.0)
	{
		return 0.0;
	}
	const double Sigma = Omega <= OmegaP ? 0.07 : 0.09;
	const double R = FMath::Exp(-FMath::Square(Omega - OmegaP) / (2.0 * Sigma * Sigma * OmegaP * OmegaP));
	return Alpha * G * G / FMath::Pow(Omega, 5.0) * FMath::Exp(-1.25 * FMath::Pow(OmegaP / Omega, 4.0)) 
	* FMath::Pow(double(Settings.PeakEnhancement), R);
}

double FWaveSpectrum::SpreadingExponent(double Omega) const
{
	const double Sp = 11.5 * FMath::Pow(G / (OmegaP * U), -2.5);
	const double Ratio = Omega / OmegaP;
	const double S = Ratio <= 1.0 ? Sp * FMath::Pow(Ratio, 5.0) : Sp * FMath::Pow(Ratio, -2.5);
	return FMath::Clamp(S * Settings.SpreadingScale, 0.5, 64.0);
}


