using UnrealBuildTool;
using System.Collections.Generic;

public class EdenThreadAndAshTarget : TargetRules
{
	public EdenThreadAndAshTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("EdenThreadAndAsh");
	}
}
