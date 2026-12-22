using UnrealBuildTool;

public class FalloutOldTarget : TargetRules
{
	public FalloutOldTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		ExtraModuleNames.AddRange(new[] { "FalloutOld", "GridNavigation" });
	}
}
