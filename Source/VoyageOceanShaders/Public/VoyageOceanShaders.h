#pragma once
#include "CoreMinimal.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphFwd.h"
namespace OceanShaders
{
	VOYAGEOCEANSHADERS_API void AddTestPatternPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, float Time);
}