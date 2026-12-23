using UnrealBuildTool;

public class DungeonForgeEditor : ModuleRules
{
	public DungeonForgeEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"Slate",
			"SlateCore",
			"DungeonForge"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"UnrealEd",
			"PropertyEditor",
			"ToolMenus",
			"DesktopPlatform",
			"WorkspaceMenuStructure",
			"ApplicationCore"
		});
	}
}
