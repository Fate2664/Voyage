#include "WaveSpectrum.h"
#include "GerstnerWaveSet.h"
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

double FWaveSpectrum::SampleSpreadAngle(double U01, double S)
{
	constexpr int32 Steps = 128;
	constexpr double Width = UE_DOUBLE_TWO_PI / Steps;
	double Cdf[Steps + 1];
	Cdf[0] = 0.0;
	for (int32 j = 0; j < Steps; j++)
	{
		const double Theta = -UE_DOUBLE_PI + (j + 0.5) * Width;
		Cdf[j + 1] = Cdf[j] + FMath::Pow(FMath::Cos(0.5 * Theta), 2.0 * S);
	}
	const double Target = U01 * Cdf[Steps];
	for (int32 j = 0; j < Steps; j++)
	{
		if (Cdf[j + 1] >= Target)
		{
			const double Frac = (Target - Cdf[j]) / FMath::Max(1e-12, Cdf[j + 1] - Cdf[j]);
			return -UE_DOUBLE_PI + (j + Frac) * Width;
		}
	}
	return 0.0;
}

TArray<FOceanGerstnerWave> FWaveSpectrum::GenerateWaves(int32 Seed, FWaveSpectrumInfo* OutInfo) const
{
	const int32 Count = FMath::Clamp(Settings.WaveCount, 1, FGerstnerWaveSet::MaxGPUWaves);
	const double KMax = UE_DOUBLE_TWO_PI / (FMath::Max(50.0, double(Settings.MinWaveLength)) / 100.0);
	const double OmegaMin = 0.5 * OmegaP;
	const double OmegaMax = FMath::Max(1.5 * OmegaMin, FMath::Min(Settings.MaxFrequencyRatio * OmegaP, FMath::Sqrt(G * KMax)));
	const double LogMin = FMath::Loge(OmegaMin);
	const double Step = (FMath::Loge(OmegaMax) - LogMin) / Count;
	const double WindRad = FMath::DegreesToRadians(double(SeaState.WindDirection));
	TArray<FOceanGerstnerWave> Waves;
	Waves.Reserve(Count);
	double M0 = 0.0;
	double SumKA = 0.0;
	for (int32 i = 0; i < Count; i++)
	{
		FRandomStream Rng(HashCombine(GetTypeHash(Seed), GetTypeHash(i)));
		const double Jitter = Rng.FRandRange(0.2f, 0.8f);
		const double DirU = Rng.FRand();
		const double Phase = Rng.FRandRange(0.f, 360.f);
		const double Lo = FMath::Exp(LogMin + i * Step);
		const double Hi = FMath::Exp(LogMin + (i + 1) * Step);
		const double Omega = FMath::Lerp(Lo, Hi, Jitter);
		const double Energy = Evaluate(Omega) * (Hi - Lo);
		M0 += Energy;
		const double Amp = FMath::Sqrt(2.0 * Energy);
		const double K = Omega * Omega / G;
		SumKA += K * Amp;
		const double Theta = WindRad + SampleSpreadAngle(DirU, SpreadingExponent(Omega));
		FOceanGerstnerWave Wave;
		Wave.WaveLength = float(UE_DOUBLE_TWO_PI / K * 100.0 );
		Wave.Amplitude = float (Amp * 100.0);
		Wave.DirectionDegrees = float(FMath::RadiansToDegrees(Theta));
		Wave.PhaseDegrees = float(Phase);
		Waves.Add(Wave);
	}
	const float Q = float(FMath::Clamp(Settings.Choppiness / FMath::Max(1e-6, SumKA), 0.0, 1.0));
	for (FOceanGerstnerWave& W : Waves)
	{
		W.Steepness = Q;
	}
	if (OutInfo)
	{
		OutInfo->PeakPeriod = UE_DOUBLE_TWO_PI / OmegaP;
		OutInfo->PeakWavelength = UE_DOUBLE_TWO_PI * G / (OmegaP * OmegaP) * 100.0;
		OutInfo->SignificantHeight = 4.0 * FMath::Sqrt(M0) * 100.0;
		OutInfo->Alpha = Alpha;
		OutInfo->WaveCount = Waves.Num();
	}
	return Waves;
}
