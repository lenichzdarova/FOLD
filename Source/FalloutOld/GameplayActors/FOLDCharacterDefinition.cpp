#include "GameplayActors/FOLDCharacterDefinition.h"

#include "Mechanics/Attributes/AttributeListConfig.h"
#include "Mechanics/Skills/SkillListConfig.h"

bool UFOLDCharacterDefinition::BuildProgression(FFOLDProgression& OutProgression) const
{
	FFOLDProgression Initial;
	Initial.Attributes = Attributes;
	const auto* Source = Cast<UFOLDStartingStatsFragment>(FindFragment(UFOLDStartingStatsFragment::StaticClass()));
	if (Source && Source->Attributes)
	{
		// The prototype initializes unspecified values to zero. Keep the definition's fallback for them.
		auto Import = [Source](FName AttributeName, int32& Attribute)
		{
			const auto Tag = FGameplayTag::RequestGameplayTag(AttributeName, false);
			const int32 Value = Source->Attributes->Attributes.FindRef(Tag);
			if (Value != 0) Attribute = Value;
		};
		Import(TEXT("Character.Attributes.Strength"), Initial.Attributes.Strength);
		Import(TEXT("Character.Attributes.Perception"), Initial.Attributes.Perception);
		Import(TEXT("Character.Attributes.Endurance"), Initial.Attributes.Endurance);
		Import(TEXT("Character.Attributes.Charisma"), Initial.Attributes.Charisma);
		Import(TEXT("Character.Attributes.Intelligence"), Initial.Attributes.Intelligence);
		Import(TEXT("Character.Attributes.Agility"), Initial.Attributes.Agility);
		Import(TEXT("Character.Attributes.Luck"), Initial.Attributes.Luck);
	}
	if (Source && Source->Skills)
	{
		for (const auto& Entry : Source->Skills->Skills)
		{
			if (!Entry.Value.bAllowed || Entry.Value.SkillLevel == 0) continue;
			Initial.Skills.Add(Entry.Key, Entry.Value.SkillLevel);
		}
		Initial.StartingSkills = Initial.Skills;
	}
	if (!Initial.IsValid()) return false;
	OutProgression = MoveTemp(Initial);
	return true;
}
