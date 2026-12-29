using UnrealBuildTool;

public class FOLDDialogueEditor : ModuleRules
{
	public FOLDDialogueEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new[]
		{
			"Core", "CoreUObject", "Engine", "FalloutOld", "GameplayTags",
			"UnrealEd", "AssetRegistry", "AssetDefinition", "GraphEditor", "PropertyEditor",
			"Slate", "SlateCore", "InputCore"
		});
	}
}
