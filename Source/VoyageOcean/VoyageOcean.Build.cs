using UnrealBuildTool;

public class VoyageOcean : ModuleRules
{
	public VoyageOcean(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[]
		{
			"Core", "CoreUObject", "Engine"
		});
		PrivateDependencyModuleNames.AddRange(new[] { "RenderCore", "RHI", "ProceduralMeshComponent", "VoyageOceanShaders" });
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new[] {"UnrealEd", "AssetTools"});
		}
	}
}