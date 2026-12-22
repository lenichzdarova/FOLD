using UnrealBuildTool;

public class FalloutOldEditorTarget : TargetRules
{
	public FalloutOldEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.AddRange(new[] { "FalloutOld", "GridNavigation" });
	}
}
