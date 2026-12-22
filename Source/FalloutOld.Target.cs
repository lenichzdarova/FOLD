using UnrealBuildTool;

public class FalloutOldTarget : TargetRules
{
	public FalloutOldTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.AddRange(new[] { "FalloutOld", "GridNavigation" });
	}
}
