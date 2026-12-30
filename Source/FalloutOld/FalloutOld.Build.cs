using UnrealBuildTool;

public class FalloutOld : ModuleRules
{
	public FalloutOld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "Json", "JsonUtilities", "GameFeatures", "EngineSettings", "PhysicsCore", "GameplayMessageRuntime" });

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"DeveloperSettings",
			"Engine",
			"InputCore",
			"UMG",
			"CommonUI",
			"CommonLoadingScreen",
			"CommonGame",
			"UIExtension",
			"CommonInput",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"GameplayTags",
			"ModularGameplay",
			"ModularGameplayActors",
			"GameplayAbilities",
			"GameplayTasks"
		});

		PublicIncludePaths.Add(ModuleDirectory);
	}
}
