#pragma once

#include "CoreMinimal.h"
#include "RenderGraphBuilder.h"
#include "RendererInterface.h"

struct FOceanFFTFrame
{
	float Time = 0.f;
	FVector4f TileSizes = FVector4f(0.f, 0.f, 0.f, 0.f);
	FVector4f Choppiness = FVector4f(0.f, 0.f, 0.f, 0.f);
	FVector4f FoamParams = FVector4f(0.5f, 4.f, 1.f, 0.f);
};

class VOYAGEOCEANSHADERS_API FOceanFFTRenderer
{
public:
	static constexpr int32 DefaultSize = 256;
	static constexpr int32 NumCascades = 3;

	void SetSpectrum(FRDGBuilder& GraphBuilder, TConstArrayView<FVector4f> H0, TConstArrayView<float> Omega, int32 InSize);
	bool HasSpectrum() const { return H0Buffer.IsValid() && OmegaBuffer.IsValid(); }
	void AddPasses(FRDGBuilder& GraphBuilder, const FOceanFFTFrame& Frame, TConstArrayView<FRDGTextureRef> Displacement,
	               TConstArrayView<FRDGTextureRef> Derivatives);
	
private:
	int32 Size = DefaultSize;		//256 or 512, must match a FFT_SIZE shader permutation
	TRefCountPtr<FRDGPooledBuffer> H0Buffer;
	TRefCountPtr<FRDGPooledBuffer> OmegaBuffer;
	TRefCountPtr<IPooledRenderTarget> FoamState;
};
