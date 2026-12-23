using UnrealBuildTool;
using System.Collections.Generic;

public class DungeonForgeHostEditorTarget : TargetRules
{
	public DungeonForgeHostEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("DungeonForgeHost");
	}
}
