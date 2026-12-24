#include "OceanFFTRenderer.h"
#include "DataDrivenShaderPlatformInfo.h"
#include "GenerateMips.h"
#include "GlobalShader.h"
#include "RenderGraphUtils.h"
#include "ShaderCompilerCore.h"
#include "ShaderParameterStruct.h"


DECLARE_GPU_STAT(OceanFFT);

class FOceanTimeSpectrumCS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FOceanTimeSpectrumCS);
	SHADER_USE_PARAMETER_STRUCT(FOceanTimeSpectrumCS, FGlobalShader);
	class FSizeDim : SHADER_PERMUTATION_SPARSE_INT("FFT_SIZE", 256, 512);
	using FPermutationDomain = TShaderPermutationDomain<FSizeDim>;
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, H0)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, Omega)
		SHADER_PARAMETER(float, Time)
		SHADER_PARAMETER(FVector4f, TileSizes)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2DArray<float4>, SpectrumOut)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}
};

IMPLEMENT_GLOBAL_SHADER(FOceanTimeSpectrumCS, "/VoyageOcean/Private/OceanFFT.usf", "TimeSpectrumCS", SF_Compute);

class FOceanFFTCS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FOceanFFTCS);
	SHADER_USE_PARAMETER_STRUCT(FOceanFFTCS, FGlobalShader);
	class FSizeDim : SHADER_PERMUTATION_SPARSE_INT("FFT_SIZE", 256, 512);
	using FPermutationDomain = TShaderPermutationDomain<FSizeDim>;
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2DArray<float4>, Spectrum)
		SHADER_PARAMETER(uint32, Vertical)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}

	static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters,
	                                         FShaderCompilerEnvironment& OutEnvironment)
	{
		FGlobalShader::ModifyCompilationEnvironment(Parameters, OutEnvironment);
		OutEnvironment.CompilerFlags.Add(CFLAG_AllowTypedUAVLoads);
	}
};

IMPLEMENT_GLOBAL_SHADER(FOceanFFTCS, "/VoyageOcean/Private/OceanFFT.usf", "FFTCS", SF_Compute);

class FOceanAssembleCS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FOceanAssembleCS);
	SHADER_USE_PARAMETER_STRUCT(FOceanAssembleCS, FGlobalShader);
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2DArray<float4>, SpectrumIn)
		SHADER_PARAMETER(uint32, CascadeIndex)
		SHADER_PARAMETER(float, Lambda)
		SHADER_PARAMETER(FVector4f, FoamParams)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, DisplacementOut)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, DerivativesOut)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2DArray<float>, FoamState)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}
};

IMPLEMENT_GLOBAL_SHADER(FOceanAssembleCS, "/VoyageOcean/Private/OceanFFT.usf", "AssembleCS", SF_Compute);

void FOceanFFTRenderer::SetSpectrum(FRDGBuilder& GraphBuilder, TConstArrayView<FVector4f> H0,
                                    TConstArrayView<float> Omega, int32 InSize)
{
	if (InSize != Size)
	{
		Size = InSize;
		FoamState.SafeRelease();
	}
	const int32 Count = NumCascades * Size * Size;
	if (H0.Num() != Count || Omega.Num() != Count)
	{
		H0Buffer.SafeRelease();
		OmegaBuffer.SafeRelease();
		return;
	}
	const FRDGBufferRef H0Rdg = CreateStructuredBuffer(GraphBuilder, TEXT("OceanFFT.H0"), sizeof(FVector4f), Count,
	                                                   H0.GetData(), Count * sizeof(FVector4f));
	const FRDGBufferRef OmegaRdg = CreateStructuredBuffer(GraphBuilder, TEXT("OceanFFT.Omega"), sizeof(float), Count,
	                                                      Omega.GetData(), Count * sizeof(float));

	H0Buffer = GraphBuilder.ConvertToExternalBuffer(H0Rdg);
	OmegaBuffer = GraphBuilder.ConvertToExternalBuffer(OmegaRdg);
}

void FOceanFFTRenderer::AddPasses(FRDGBuilder& GraphBuilder, const FOceanFFTFrame& Frame,
                                  TConstArrayView<FRDGTextureRef> Displacement,
                                  TConstArrayView<FRDGTextureRef> Derivatives)
{
	check(Displacement.Num() == NumCascades && Derivatives.Num() == NumCascades);
	if (!HasSpectrum() || Displacement[0]->Desc.Extent.X != Size)
	{
		return;
	}
	RDG_EVENT_SCOPE_STAT(GraphBuilder, OceanFFT, "OceanFFT");
	FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	const FIntPoint Extent(Size, Size);
	const FRDGTextureRef Spectrum = GraphBuilder.CreateTexture(FRDGTextureDesc::Create2DArray(
		                                                           Extent, PF_A32B32G32R32F, FClearValueBinding::None,
		                                                           TexCreate_ShaderResource | TexCreate_UAV,
		                                                           NumCascades * 2), TEXT("OceanFFT.Spectrum"));
	FRDGTextureRef Foam;
	if (FoamState.IsValid())
	{
		Foam = GraphBuilder.RegisterExternalTexture(FoamState);
	}
	else
	{
		Foam = GraphBuilder.CreateTexture(
			FRDGTextureDesc::Create2DArray(Extent, PF_R32_FLOAT, FClearValueBinding::Black,
			                               TexCreate_ShaderResource | TexCreate_UAV, NumCascades),
			TEXT("OceanFFT.Foam"));
		AddClearUAVPass(GraphBuilder, GraphBuilder.CreateUAV(Foam), 0.f);
		FoamState = GraphBuilder.ConvertToExternalTexture(Foam);
	}
	{
		FOceanTimeSpectrumCS::FPermutationDomain Permutation;
		Permutation.Set<FOceanTimeSpectrumCS::FSizeDim>(Size);
		TShaderMapRef<FOceanTimeSpectrumCS> Shader(ShaderMap, Permutation);
		FOceanTimeSpectrumCS::FParameters* P = GraphBuilder.AllocParameters<FOceanTimeSpectrumCS::FParameters>();
		P->H0 = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(H0Buffer));
		P->Omega = GraphBuilder.CreateSRV(GraphBuilder.RegisterExternalBuffer(OmegaBuffer));
		P->Time = Frame.Time;
		P->TileSizes = Frame.TileSizes;
		P->SpectrumOut = GraphBuilder.CreateUAV(Spectrum);
		FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("TimeSpectrum"), Shader, P,
		                             FIntVector(Size / 8, Size / 8, NumCascades));
	}

	{
		FOceanFFTCS::FPermutationDomain Permutation;
		Permutation.Set<FOceanFFTCS::FSizeDim>(Size);
		TShaderMapRef<FOceanFFTCS> Shader(ShaderMap, Permutation);
		for (uint32 Vertical = 0; Vertical < 2; ++Vertical)
		{
			FOceanFFTCS::FParameters* P = GraphBuilder.AllocParameters<FOceanFFTCS::FParameters>();
			P->Spectrum = GraphBuilder.CreateUAV(Spectrum);
			P->Vertical = Vertical;
			FComputeShaderUtils::AddPass(GraphBuilder,
			                             RDG_EVENT_NAME("IFFT %s", Vertical ? TEXT("Columns") : TEXT("Rows")), Shader,
			                             P, FIntVector(Size, NumCascades * 2, 1));
		}
	}

	{
		TShaderMapRef<FOceanAssembleCS> Shader(ShaderMap);
		FGenerateMipsParams MipParams;
		MipParams.AddressU = AM_Wrap;
		MipParams.AddressV = AM_Wrap;
		for (int32 C = 0; C < NumCascades; ++C)
		{
			FOceanAssembleCS::FParameters* P = GraphBuilder.AllocParameters<FOceanAssembleCS::FParameters>();
			P->SpectrumIn = Spectrum;
			P->CascadeIndex = uint32(C);
			P->Lambda = Frame.Choppiness[C];
			P->DisplacementOut = GraphBuilder.CreateUAV(Displacement[C]);
			P->DerivativesOut = GraphBuilder.CreateUAV(Derivatives[C]);
			P->FoamParams = Frame.FoamParams;
			P->FoamState = GraphBuilder.CreateUAV(Foam);
			FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("Assemble %d", C), Shader, P,
			                             FComputeShaderUtils::GetGroupCount(Extent, 8));
			FGenerateMips::Execute(GraphBuilder, GMaxRHIFeatureLevel, Displacement[C], MipParams);
			FGenerateMips::Execute(GraphBuilder, GMaxRHIFeatureLevel, Derivatives[C], MipParams);
		}
	}
}
