// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class CommonLoadingScreen : ModuleRules
{
	public CommonLoadingScreen(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new[]
		{
			"Slate", "SlateCore", "InputCore", "PreLoadScreen", "RenderCore", "DeveloperSettings", "UMG"
		});
	}
}
