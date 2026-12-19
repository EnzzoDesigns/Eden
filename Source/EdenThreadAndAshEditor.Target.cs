using UnrealBuildTool;
using System.Collections.Generic;

public class EdenThreadAndAshEditorTarget : TargetRules
{
	public EdenThreadAndAshEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("EdenThreadAndAsh");
	}
}
