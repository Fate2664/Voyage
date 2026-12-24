#pragma once

#include "CoreMinimal.h"
#include "OceanTypes.h"

struct VOYAGEOCEAN_API FOceanFFTCascade
{
	double TileSize = 0.0;
	double KMin = 0.0;
	double KMax = 0.0;
	double SignificantHeight = 0.0;
	double RMSSlope = 0.0;
	float Choppiness = 0.f;
	bool bFoldLimit = false;
	int32 ActiveModes = 0;
};

struct VOYAGEOCEAN_API FOceanFFTData
{
	static constexpr int32 NumCascades = 3;
	static constexpr double LoopPeriod = 1000.0;
	int32 Size = 256;		//Texels along each side of a cascade
	int32 TexelsPerCascade() const { return Size * Size; }
	TArray<FVector4f> H0;
	TArray<float> Omega;
	FOceanFFTCascade Cascades[NumCascades];
	double SignificantHeight = 0.0;
	double ExpectedSignificantHeight = 0.0;
	double BuildMs = 0.0;
	TArray<FOceanGerstnerWave> PhysicsWaves;	//Largest waves
	TArray<uint8> PhysicsWaveCascades;		//Which cascade each physics wave came from
	double PhysicsEnergy = 0.0;
};

class VOYAGEOCEAN_API FOceanFFTSpectrum
{
public:
	static FOceanFFTData Build(const FOceanSeaState& SeaState, const FOceanSpectrumSettings& SpectrumSettings,
	                           const FOceanFFTSettings& FFTSettings, int32 Seed);
	static void ApplyChoppiness(FOceanFFTData& Data, const FOceanFFTSettings& FFTSettings);
	static void LogSummary(const FOceanFFTData& Data);
};
