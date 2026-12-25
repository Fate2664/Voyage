#include "OceanFFTSpectrum.h"
#include <cmath>

#include "WaveSpectrum.h"
#include "HAL/PlatformTime.h"
#include "VoyageOcean.h"

namespace
{
	int32 SignedIndex(int32 I, int32 N) { return I < N / 2 ? I : I - N; }
	int32 NegatedIndex(int32 I, int32 N) { return (N - I) & (N - 1); }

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

	//Numbers a wave by its frequency rather than its texel, so changing the resolution adds detail but keeps the same swell.
	//Waves that fit in a 256 grid keep the number they have there
	int32 WaveSeedIndex(int32 X, int32 Y, int32 N)
	{
		constexpr int32 BaseN = 256;
		const int32 SX = SignedIndex(X, N);
		const int32 SY = SignedIndex(Y, N);
		if (FMath::Abs(SX) < BaseN / 2 && FMath::Abs(SY) < BaseN / 2)
		{
			return (SY & (BaseN - 1)) * BaseN + (SX & (BaseN - 1));
		}
		return BaseN * BaseN + Y * N + X;
	}

	double SpreadingNorm(double S)
	{
		return FMath::Exp(std::lgamma(S + 1.0) - std::lgamma(S + 0.5)) / (2.0 * FMath::Sqrt(UE_DOUBLE_PI));
	}

	struct FPhysicsMode
	{
		float Amplitude;
		int32 Cascade;
		int32 Texel;
	};

	void ExtractPhysicsWaves(FOceanFFTData& Data, int32 WaveCount)
	{
		const int32 GridSize = Data.Size;
		const int32 TexelCount = Data.TexelsPerCascade();
		TArray<FPhysicsMode> Modes;
		double TotalEnergy = 0.0;
		for (int32 C = 0; C < FOceanFFTData::NumCascades; C++)
		{
			for (int32 Texel = 0; Texel < TexelCount; Texel++)
			{
				const FVector4f& H = Data.H0[C * TexelCount + Texel];
				const double A = 2.0 * FMath::Sqrt(double(H.X) * H.X + double(H.Y) * H.Y);
				if (A > 0.0)
				{
					Modes.Add({float(A), C, Texel});
					TotalEnergy += 0.5 * A * A;
				}
			}
		}
		Modes.Sort([](const FPhysicsMode& L, const FPhysicsMode& R)
		{
			if (L.Amplitude != R.Amplitude) { return L.Amplitude > R.Amplitude; }
			if (L.Cascade != R.Cascade) { return L.Cascade < R.Cascade; }
			return L.Texel < R.Texel;
		});
		const int32 Count = FMath::Clamp(WaveCount, 0, Modes.Num());
		Data.PhysicsWaves.Reset(Count);
		Data.PhysicsWaveCascades.Reset(Count);
		double KeptEnergy = 0.0;
		for (int32 i = 0; i < Count; i++)
		{
			const FPhysicsMode& Mode = Modes[i];
			const FOceanFFTCascade& Cascade = Data.Cascades[Mode.Cascade];
			const int32 Flat = Mode.Cascade * TexelCount + Mode.Texel;
			const FVector4f& H = Data.H0[Flat];
			const FVector2D K = FVector2D(SignedIndex(Mode.Texel % GridSize, GridSize), SignedIndex(Mode.Texel / GridSize, GridSize)) * (
				UE_DOUBLE_TWO_PI / Cascade.TileSize);
			FOceanGerstnerWave Wave;
			Wave.WaveLength = float(UE_DOUBLE_TWO_PI / K.Size());
			Wave.Amplitude = Mode.Amplitude;
			Wave.DirectionDegrees = float(FMath::RadiansToDegrees(FMath::Atan2(K.Y, K.X)));
			Wave.Steepness = Cascade.Choppiness;
			Wave.PhaseDegrees = float(FMath::RadiansToDegrees(FMath::Atan2(double(H.Y), double(H.X)) + UE_DOUBLE_HALF_PI));
			Wave.AngularFrequency = Data.Omega[Flat];
			Data.PhysicsWaves.Add(Wave);
			Data.PhysicsWaveCascades.Add(uint8(Mode.Cascade));
			KeptEnergy += 0.5 * double(Mode.Amplitude) * Mode.Amplitude;
		}
		Data.PhysicsEnergy = TotalEnergy > 0.0 ? KeptEnergy / TotalEnergy : 0.0;
	}
}

FOceanFFTData FOceanFFTSpectrum::Build(const FOceanSeaState& SeaState, const FOceanSpectrumSettings& SpectrumSettings,
                                       const FOceanFFTSettings& FFTSettings, int32 Seed)
{
	constexpr double G = 9.81;
	const int32 N = FFTSettings.GetSize();
	const double MinTexelsPerWave = FMath::Clamp(double(FFTSettings.MinTexelsPerWave), 3.0, 16.0);
	const double StartSeconds = FPlatformTime::Seconds();
	constexpr int32 NumCascades = FOceanFFTData::NumCascades;
	FOceanFFTData Data;
	Data.Size = N;
	const int32 TexelsPerCascade = Data.TexelsPerCascade();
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
				const FVector2D K(SignedIndex(X, N) * DK, SignedIndex(Y, N) * DK);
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
				const double Variance = FMath::Square(double(FFTSettings.AmplitudeScale)) * Spectrum.Evaluate(W) *
					DOmegaDK / KLen * Spread * DK * DK;
				if (Variance <= 0.0)
				{
					continue;
				}
				const int32 Index = Y * N + X;
				const FVector2D H = GaussianPair(Seed, C, WaveSeedIndex(X, Y, N)) * (0.5 * FMath::Sqrt(Variance));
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
				const FVector2D B = H0Raw[NegatedIndex(Y, N) * N + NegatedIndex(X, N)] * 100.0;
				Packed[Y * N + X] = FVector4f(float(A.X), float(A.Y), float(B.X), float(-B.Y));
			}
		}
		Info.SignificantHeight = 4.0 * FMath::Sqrt(M0) * 100.0;
		Info.RMSSlope = FMath::Sqrt(Slope2);
		TotalM0 += M0;
		TotalExpectedM0 += ExpectedM0;
	}
	Data.SignificantHeight = 4.0 * FMath::Sqrt(TotalM0) * 100.0;
	Data.ExpectedSignificantHeight = 4.0 * FMath::Sqrt(TotalExpectedM0) * 100.0;
	ExtractPhysicsWaves(Data, FFTSettings.PhysicsWaveCount);
	ApplyChoppiness(Data, FFTSettings);
	Data.BuildMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
	return Data;
}

void FOceanFFTSpectrum::ApplyChoppiness(FOceanFFTData& Data, const FOceanFFTSettings& FFTSettings)
{
	for (FOceanFFTCascade& Info : Data.Cascades)
	{
		const double Cap = FFTSettings.FoldLimit / FMath::Max(Info.RMSSlope, 1e-6);
		Info.bFoldLimit = Cap < FFTSettings.Choppiness;
		Info.Choppiness = float(FMath::Min(double(FFTSettings.Choppiness), Cap));
	}
	for (int32 i = 0; i < Data.PhysicsWaves.Num(); i++)
	{
		Data.PhysicsWaves[i].Steepness = Data.Cascades[Data.PhysicsWaveCascades[i]].Choppiness;
	}
}

#pragma region Logging

void FOceanFFTSpectrum::LogSummary(const FOceanFFTData& Data)
{
	double Fold2 = 0.0;
	for (const FOceanFFTCascade& Info : Data.Cascades)
	{
		Fold2 += FMath::Square(Info.Choppiness * Info.RMSSlope);
	}
	UE_LOG(LogOcean, Log, TEXT("Ocean FFT: Hs=%.2fm (spectrum %.2fm)  fold index %.2f  build %.1fms"),
	   Data.SignificantHeight / 100.0, Data.ExpectedSignificantHeight / 100.0, FMath::Sqrt(Fold2), Data.BuildMs);
	for (int32 C = 0; C < FOceanFFTData::NumCascades; C++)
	{
		const FOceanFFTCascade& Info = Data.Cascades[C];
		const double Longest = Info.KMin > 0.0 ? UE_DOUBLE_TWO_PI / Info.KMin : Info.TileSize / 100.0;
		UE_LOG(LogOcean, Log,
		       TEXT("  cascade %d: tile %.0fm  waves %.1f-%.2fm  modes %d  Hs %.2fm  RMS slope %.3f  choppiness %.2f%s"
		       ),
		       C, Info.TileSize / 100.0, Longest, UE_DOUBLE_TWO_PI / Info.KMax, Info.ActiveModes,
		       Info.SignificantHeight / 100.0, Info.RMSSlope, Info.Choppiness,
		       Info.bFoldLimit ? TEXT(" (capped by FoldLimit)") : TEXT(""));
	}
	if (Data.PhysicsWaves.Num() > 0)
	{
		UE_LOG(LogOcean, Log, TEXT("  physics: %d waves carry %.1f%% of the wave energy  amplitude %.2f-%.2fm"),
			   Data.PhysicsWaves.Num(), Data.PhysicsEnergy * 100.0,
			   Data.PhysicsWaves[0].Amplitude / 100.0, Data.PhysicsWaves.Last().Amplitude / 100.0);
	}
}
#pragma endregion