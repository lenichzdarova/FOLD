using UnrealBuildTool;

public class FalloutOld : ModuleRules
{
	public FalloutOld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "PhysicsCore", "GameplayMessageRuntime" });

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"UMG",
			"CommonUI",
			"CommonInput",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"GameplayTags",
			"ModularGameplay",
			"GameplayAbilities",
			"GameplayTasks"
		});

		PublicIncludePaths.Add(ModuleDirectory);
	}
}
