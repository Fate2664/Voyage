#include "GerstnerWaveSet.h"
#include "Async/ParallelFor.h"
#include "VoyageOcean.h"

namespace
{
	constexpr double GravityCm = 980.665;
	constexpr double MaxPhysicalKA = 0.45;
}

FGerstnerWaveSet::FGerstnerWaveSet(TConstArrayView<FOceanGerstnerWave> InWaves, double InSeaLevel, int32 InHeightIterations) : SeaLevel(InSeaLevel),
                                                            HeightIterations(FMath::Max(InHeightIterations, 1))
{
	Waves.Reserve(InWaves.Num());
	for (const FOceanGerstnerWave& Wave : InWaves)
	{
		if (Wave.WaveLength < 10.f || Wave.Amplitude <= 0.f)
		{
			continue;
		}

		const double DirRad = FMath::DegreesToRadians(static_cast<double>(Wave.DirectionDegrees));
		FWaveRuntime R;
		R.Dir = FVector2D(FMath::Cos(DirRad), FMath::Sin(DirRad));
		R.K = UE_DOUBLE_TWO_PI / Wave.WaveLength;
		R.Omega = Wave.AngularFrequency > 0.f ? double(Wave.AngularFrequency) : FMath::Sqrt(GravityCm * R.K);
		R.Amplitude = Wave.Amplitude;
		R.QA = FMath::Clamp(static_cast<double>(Wave.Steepness), 0.0, 4.0) * Wave.Amplitude;
		R.Phase = FMath::DegreesToRadians(static_cast<double>(Wave.PhaseDegrees));

		if (R.K * R.Amplitude > MaxPhysicalKA)
		{
			UE_LOG(LogOcean, Warning,
			       TEXT("Gerstner wave L=%.0fcm A=%.0fcm is steeper than a real wave can be (kA=%.2f > %.2f)."),
			       Wave.WaveLength, Wave.Amplitude, R.K * R.Amplitude, MaxPhysicalKA);
		}
		SteepnessSum += R.QA * R.K;
		Waves.Add(R);
	}

}

FGerstnerWaveSet::FPhaseArray FGerstnerWaveSet::GetPhases(double Time) const
{
	FPhaseArray Phases;
	Phases.Reserve(Waves.Num());
	for (const FWaveRuntime& Wave : Waves)
	{
		Phases.Add(Wave.Phase - FMath::Fmod(Wave.Omega * Time, UE_DOUBLE_TWO_PI));
	}
	return Phases;
}

FVector FGerstnerWaveSet::GetDisplacement(const FVector2D& RestXY, double Time) const
{
	FVector D;
	Evaluate(RestXY, GetPhases(Time), D, nullptr);
	return D;
}

double FGerstnerWaveSet::GetHeight(const FVector2D& WorldXY, double Time) const
{
	const FPhaseArray Phases = GetPhases(Time);
	FVector D;
	Evaluate(FindRestPosition(WorldXY, Phases), Phases, D, nullptr);
	return SeaLevel + D.Z;
}

FVector FGerstnerWaveSet::GetNormal(const FVector2D& WorldXY, double Time) const
{
	const FPhaseArray Phases = GetPhases(Time);
	FVector D, Normal;
	Evaluate(FindRestPosition(WorldXY, Phases), Phases, D, &Normal);
	return Normal;
}

void FGerstnerWaveSet::SampleSurface(TConstArrayView<FVector2D> WorldXY, double Time,
	TArrayView<FOceanSurfaceSample> OutSamples) const
{
	check(WorldXY.Num() == OutSamples.Num());
	const FPhaseArray Phases = GetPhases(Time);
	ParallelFor(WorldXY.Num(), [&](int32 i)
	{
		FVector D, Normal;
		Evaluate(FindRestPosition(WorldXY[i], Phases), Phases, D, &Normal);
		OutSamples[i].Height = SeaLevel + D.Z;
		OutSamples[i].Normal = Normal;
	});
}

FVector2D FGerstnerWaveSet::FindRestPosition(const FVector2D& WorldXY, double Time) const
{
	return FindRestPosition(WorldXY, GetPhases(Time));
}

FVector2D FGerstnerWaveSet::FindRestPosition(const FVector2D& WorldXY, const FPhaseArray& Phases) const
{
	FVector2D Rest = WorldXY;
	for (int32 i = 0; i < HeightIterations; ++i)
	{
		FVector D;
		Evaluate(Rest, Phases, D, nullptr);
		Rest = WorldXY - FVector2D(D.X, D.Y);
	}
	return Rest;
}

void FGerstnerWaveSet::Evaluate(const FVector2D& RestXY, const FPhaseArray& Phases, FVector& OutDisplacement,
                                FVector* OutNormal) const
{
	OutDisplacement = FVector::ZeroVector;
	
	FVector dPdx(1.0, 0.0, 0.0);
	FVector dPdy(0.0, 1.0, 0.0);
	for (int32 i = 0; i < Waves.Num(); ++i)
	{
		const FWaveRuntime& W = Waves[i];
		const double Theta = W.K * FVector2D::DotProduct(W.Dir, RestXY) + Phases[i];
		const double S = FMath::Sin(Theta);
		const double C = FMath::Cos(Theta);
		
		OutDisplacement.X += W.QA * W.Dir.X * C;
		OutDisplacement.Y += W.QA * W.Dir.Y * C;
		OutDisplacement.Z += W.Amplitude * S;
		if (OutNormal)
		{
			const double QAKS = W.QA * W.K * S;
			const double AKC = W.Amplitude * W.K * C;
			dPdx.X -= QAKS * W.Dir.X * W.Dir.X;
			dPdx.Y -= QAKS * W.Dir.X * W.Dir.Y;
			dPdx.Z += AKC  * W.Dir.X;
			dPdy.X -= QAKS * W.Dir.X * W.Dir.Y;
			dPdy.Y -= QAKS * W.Dir.Y * W.Dir.Y;
			dPdy.Z += AKC  * W.Dir.Y;
		}
	}
	if (OutNormal)
	{
		*OutNormal = FVector::CrossProduct(dPdx, dPdy).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	}
}

