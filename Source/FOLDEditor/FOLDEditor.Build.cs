using UnrealBuildTool;

public class FOLDEditor : ModuleRules
{
	public FOLDEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new[]
		{
			"Core", "CoreUObject", "Engine", "EngineSettings", "AssetRegistry", "FalloutOld",
			"GameplayAbilities", "GameplayTags", "GameplayTasks", "UMG", "CommonUI",
			"UIExtension", "EnhancedInput", "SlateCore", "InputCore", "UnrealEd", "NavigationSystem", "AIModule", "DeveloperSettings"
		});
	}
}
