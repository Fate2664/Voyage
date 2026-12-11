#include "OceanFFTSpectrum.h"
#include <cmath>

#include "WaveSpectrum.h"
#include "HAL/PlatformTime.h"
#include "VoyageOcean.h"

namespace
{
	int32 SignedIndex(int32 I) { return I < FOceanFFTData::Size / 2 ? I : I - FOceanFFTData::Size; }
	int32 NegatedIndex(int32 I) { return (FOceanFFTData::Size - I) & (FOceanFFTData::Size - 1); }
	constexpr int32 MinTexelsPerWave = 8;

	uint32 PcgHash(uint32 V)
	{
		const uint32 State = V * 747796405u + 2891336453u;
		const uint32 Word = ((State >> ((State >> 28u) + 4u)) ^ State) * 277803737u;
		return (Word >> 22u) ^ Word;
	}

	FVector2D GaussianPair(int32 Seed, int32 Cascade, int32 Texel)
	{
		const uint32 H = PcgHash(PcgHash(PcgHash(uint32(Seed)) ^ uint32(Cascade)) ^ uint32(Texel));
		const double U1 = (double(H) + 0.5) / 4294967296.0;
		const double U2 = (double(PcgHash(H ^ 0x9E3779B9u)) + 0.5) / 4294967296.0;
		const double R = FMath::Sqrt(-2.0 * FMath::Loge(U1));
		return FVector2D(R * FMath::Cos(UE_DOUBLE_TWO_PI * U2), R * FMath::Sin(UE_DOUBLE_TWO_PI * U2));
	}

	double SpreadingNorm(double S)
	{
		return FMath::Exp(std::lgamma(S + 1.0) - std::lgamma(S + 0.5)) / (2.0 * FMath::Sqrt(UE_DOUBLE_PI));
	}

}

FOceanFFTData FOceanFFTSpectrum::Build(const FOceanSeaState& SeaState, const FOceanSpectrumSettings& SpectrumSettings,
                                       const FOceanFFTSettings& FFTSettings, int32 Seed)
{
	constexpr double G = 9.81;
	constexpr int32 N = FOceanFFTData::Size;
	const double StartSeconds = FPlatformTime::Seconds();
	constexpr int32 NumCascades = FOceanFFTData::NumCascades;
	constexpr int32 TexelsPerCascade = FOceanFFTData::TexelsPerCascade;
	FOceanFFTData Data;
	Data.H0.SetNumZeroed(NumCascades * TexelsPerCascade);
	Data.Omega.SetNumZeroed(NumCascades * TexelsPerCascade);
	const FWaveSpectrum Spectrum(SeaState, SpectrumSettings);
	const double WindRad = FMath::DegreesToRadians(double(SeaState.WindDirection));
	const double OmegaStep = UE_DOUBLE_TWO_PI / FOceanFFTData::LoopPeriod;
	const double Sizes[NumCascades] = {FFTSettings.Cascade0Size, FFTSettings.Cascade1Size, FFTSettings.Cascade2Size};
	TArray<FVector2D> H0Raw;
	H0Raw.SetNumZeroed(TexelsPerCascade);
	double KCovered = 0.0;
	double TotalM0 = 0.0;
	double TotalExpectedM0 = 0.0;
	for (int32 C = 0; C < NumCascades; C++)
	{
		FOceanFFTCascade& Info = Data.Cascades[C];
		const double L = Sizes[C];
		const double DK = UE_DOUBLE_TWO_PI / L;
		Info.TileSize = L * 100.0;
		Info.KMin = KCovered;
		Info.KMax = UE_DOUBLE_TWO_PI * N / (MinTexelsPerWave * L);
		KCovered = FMath::Max(KCovered, Info.KMax);
		FMemory::Memzero(H0Raw.GetData(), H0Raw.Num() * sizeof(FVector2D));
		float* Omega = Data.Omega.GetData() + C * TexelsPerCascade;
		double M0 = 0.0;
		double ExpectedM0 = 0.0;
		double Slope2 = 0.0;
		for (int32 Y = 0; Y < N; Y++)
		{
			for (int32 X = 0; X < N; X++)
			{
				if (X == N / 2 || Y == N / 2)
				{
					continue;
				}
				const FVector2D K(SignedIndex(X) * DK, SignedIndex(Y) * DK);
				const double KLen = K.Size();
				if (KLen <= 0.0 || KLen < Info.KMin || KLen >= Info.KMax)
				{
					continue;
				}
				const double W = FMath::Sqrt(G * KLen);
				const double DOmegaDK = 0.5 * G / W;
				const double Theta = FMath::UnwindRadians(FMath::Atan2(K.Y, K.X) - WindRad);
				const double S = Spectrum.SpreadingExponent(W);
				const double Spread = SpreadingNorm(S) * FMath::Pow(FMath::Cos(0.5 * Theta), 2.0 * S);
				const double Variance = Spectrum.Evaluate(W) * DOmegaDK / KLen * Spread * DK * DK;
				if (Variance <= 0.0)
				{
					continue;
				}
				const int32 Index = Y * N + X;
				const FVector2D H = GaussianPair(Seed, C, Index) * (0.5 * FMath::Sqrt(Variance));
				H0Raw[Index] = H;
				Omega[Index] = float(FMath::Max(1.0, FMath::RoundHalfFromZero(W / OmegaStep)) * OmegaStep);
				const double Realised = 2.0 * H.SizeSquared();
				M0 += Realised;
				ExpectedM0 += Variance;
				Slope2 += KLen * KLen * Realised;
				++Info.ActiveModes;
			}
		}
		if (FFTSettings.bMatchSpectrumEnergy && M0 > 0.0)
		{
			const double Scale = FMath::Sqrt(ExpectedM0 / M0);
			for (FVector2D& H : H0Raw)
			{
				H *= Scale;
			}
			Slope2 *= ExpectedM0 / M0;
			M0 = ExpectedM0;
		}
		FVector4f* Packed = Data.H0.GetData() + C * TexelsPerCascade;
		for (int32 Y = 0; Y < N; Y++)
		{
			for (int32 X = 0; X < N; X++)
			{
				const FVector2D A = H0Raw[Y * N + X] * 100.0;
				const FVector2D B = H0Raw[NegatedIndex(Y) * N + NegatedIndex(X)] * 100.0;
				Packed[Y * N + X] = FVector4f(float(A.X), float(A.Y), float(B.X), float(-B.Y));
			}
		}
		Info.SignificantHeight = 4.0 * FMath::Sqrt(M0) * 100.0;
		Info.RMSSlope = FMath::Sqrt(Slope2);
		const double Cap = FFTSettings.FoldLimit / FMath::Max(Info.RMSSlope, 1e-6);
		Info.bFoldLimit = Cap < FFTSettings.Choppiness;
		Info.Choppiness = float(FMath::Min(double(FFTSettings.Choppiness), Cap));
		TotalM0 += M0;
		TotalExpectedM0 += ExpectedM0;
	}
	Data.SignificantHeight = 4.0 * FMath::Sqrt(TotalM0) * 100.0;
	Data.ExpectedSignificantHeight = 4.0 * FMath::Sqrt(TotalExpectedM0) * 100.0;
	Data.BuildMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
	return Data;
}

void FOceanFFTSpectrum::LogSummary(const FOceanFFTData& Data, double GerstnerSignificantHeight)
{
	double Fold2 = 0.0;
	for (const FOceanFFTCascade& Info : Data.Cascades)
	{
		Fold2 += FMath::Square(Info.Choppiness * Info.RMSSlope);
	}
	const double Diff = GerstnerSignificantHeight > 0.0
		                    ? 100.0 * (Data.SignificantHeight / GerstnerSignificantHeight - 1.0)
		                    : 0.0;
	UE_LOG(LogOcean, Log, TEXT("Ocean FFT: Hs=%.2fm (spectrum %.2fm, Gerstner %.2fm, %+.1f%%)  fold index %.2f  build %.1fms"),
		   Data.SignificantHeight / 100.0, Data.ExpectedSignificantHeight / 100.0, GerstnerSignificantHeight / 100.0,
		   Diff, FMath::Sqrt(Fold2), Data.BuildMs);
	for (int32 C = 0; C < FOceanFFTData::NumCascades; C++)
	{
		const FOceanFFTCascade& Info = Data.Cascades[C];
		const double Longest = Info.KMin > 0.0 ? UE_DOUBLE_TWO_PI / Info.KMin : Info.TileSize / 100.0;
		UE_LOG(LogOcean, Log,
			   TEXT("  cascade %d: tile %.0fm  waves %.1f-%.2fm  modes %d  Hs %.2fm  RMS slope %.3f  choppiness %.2f%s"),
			   C, Info.TileSize / 100.0, Longest, UE_DOUBLE_TWO_PI / Info.KMax, Info.ActiveModes,
			   Info.SignificantHeight / 100.0, Info.RMSSlope, Info.Choppiness,
			   Info.bFoldLimit ? TEXT(" (capped by FoldLimit)") : TEXT(""));
	}
}
