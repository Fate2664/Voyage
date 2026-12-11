#include "GlobalShader.h"
#include "ShaderParameterStruct.h"
#include "VoyageOceanShaders.h"
#include "DataDrivenShaderPlatformInfo.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"

class FOceanTestCS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FOceanTestCS)
	SHADER_USE_PARAMETER_STRUCT(FOceanTestCS, FGlobalShader);
	static constexpr int32 GroupSize = 8;
	BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
		SHADER_PARAMETER(FIntPoint, Size)
		SHADER_PARAMETER(float, Time)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, Output)
	END_SHADER_PARAMETER_STRUCT()

	static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
	{
		return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
	}

	static void ModifyCompilationEnvironment(const FGlobalShaderPermutationParameters& Parameters,
	                                         FShaderCompilerEnvironment& OutEnvironment)
	{
		FGlobalShader::ModifyCompilationEnvironment(Parameters, OutEnvironment);
		OutEnvironment.SetDefine(TEXT("THREADGROUP_SIZE"), GroupSize);
	}
};

IMPLEMENT_GLOBAL_SHADER(FOceanTestCS, "/VoyageOcean/Private/OceanTest.usf", "MainCS", SF_Compute);

void OceanShaders::AddTestPatternPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, float Time)
{
	const FIntPoint Size = Output->Desc.Extent;
	FOceanTestCS::FParameters* Parameters = GraphBuilder.AllocParameters<FOceanTestCS::FParameters>();
	Parameters->Size = Size;
	Parameters->Time = Time;
	Parameters->Output = GraphBuilder.CreateUAV(Output);
	TShaderMapRef<FOceanTestCS> Shader(GetGlobalShaderMap(GMaxRHIFeatureLevel));
	FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("OceanTestPattern %dx%d", Size.X, Size.Y), Shader,
	                             Parameters, FComputeShaderUtils::GetGroupCount(Size, FOceanTestCS::GroupSize));
}
