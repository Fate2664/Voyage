#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "InputCoreTypes.h"
#include "InputCoreTypes.h"
#include "InputCoreTypes.h"
#include "IOceanWaveQuery.h"

struct FOceanCrestShape
{
	double Strength = 0.0;
	double Hs = 0.0;
	bool IsActive() const { return Strength > 0.0 && Hs > 0.0; }
	double ClampZ(double Z) const { return FMath::Max(Z, -Hs / (2.0 * Strength)); }

	double Sharpen(double Z) const
	{
		if (!IsActive()) { return Z; }
		const double C = ClampZ(Z);
		return C + Strength * (C * C - FMath::Square(Hs * 0.25)) / Hs;
	}

	double SlopeScale(double Z) const
	{
		if (!IsActive()) { return 1.0; }
		return 1.0 + 2.0 * Strength * ClampZ(Z) / Hs;
	}
};

class FCrestSharpenedWaveQuery final : public IOceanWaveQuery
{
public:
	FCrestSharpenedWaveQuery(TSharedRef<const IOceanWaveQuery> InInner, double InSeaLevel,
	                         const FOceanCrestShape& InShape) : Inner(MoveTemp(InInner)), SeaLevel(InSeaLevel), Shape(InShape)
	{
	}
	virtual FVector GetDisplacement(const FVector2D& RestXY, double Time) const override
	{
		FVector D = Inner->GetDisplacement(RestXY, Time);
		D.Z = Shape.Sharpen(D.Z);
		return D;
	}
	virtual double GetHeight(const FVector2D& WorldXY, double Time) const override
	{
		return SeaLevel + Shape.Sharpen(Inner->GetHeight(WorldXY, Time) - SeaLevel);
	}
	virtual FVector GetNormal(const FVector2D& WorldXY, double Time) const override
	{
		return Tilt(Inner->GetNormal(WorldXY, Time), Inner->GetHeight(WorldXY, Time) - SeaLevel);
	}
	virtual void SampleSurface(TConstArrayView<FVector2D> WorldXY, double Time, TArrayView<FOceanSurfaceSample> OutSamples) const override
	{
		Inner->SampleSurface(WorldXY, Time, OutSamples);
		for (FOceanSurfaceSample& Sample : OutSamples)
		{
			const double Z = Sample.Height - SeaLevel;
			Sample.Height = SeaLevel + Shape.Sharpen(Z);
			Sample.Normal = Tilt(Sample.Normal, Z);
		}
	}
	
private:
	FVector Tilt(const FVector& Normal, double Z) const
	{
		const double F = Shape.SlopeScale(Z);
		return FVector(Normal.X * F, Normal.Y * F, Normal.Z).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	}
	TSharedRef<const IOceanWaveQuery> Inner;
	double SeaLevel;
	FOceanCrestShape Shape;
};
