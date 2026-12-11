#include "Modules/ModuleManager.h"
#include "Misc/Paths.h"
#include "ShaderCore.h"

class FVoyageOceanShadersModule final : public IModuleInterface
{
	public:
	virtual void StartupModule() override
	{
		const FString ShaderDir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Shaders")));
		AddShaderSourceDirectoryMapping(TEXT("/VoyageOcean"), ShaderDir);
	}
};
IMPLEMENT_MODULE(FVoyageOceanShadersModule, VoyageOceanShaders);