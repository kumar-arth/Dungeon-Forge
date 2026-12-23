using UnrealBuildTool;

public class DungeonForgeHost : ModuleRules
{
	public DungeonForgeHost(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"DungeonForge"
		});
	}
}
