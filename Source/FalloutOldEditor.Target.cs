using UnrealBuildTool;

public class FalloutOldEditorTarget : TargetRules
{
	public FalloutOldEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		ExtraModuleNames.AddRange(new[] { "FalloutOld", "GridNavigation" });
	}
}
