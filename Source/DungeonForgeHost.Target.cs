using UnrealBuildTool;
using System.Collections.Generic;

public class DungeonForgeHostTarget : TargetRules
{
	public DungeonForgeHostTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("DungeonForgeHost");
	}
}
