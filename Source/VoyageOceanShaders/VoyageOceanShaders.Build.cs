using UnrealBuildTool;

public class VoyageOceanShaders : ModuleRules
{
	public VoyageOceanShaders(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "RenderCore", "RHI" });
		PrivateDependencyModuleNames.AddRange(new[] { "CoreUObject" });
	}
}