#include "GameplayAbilities/FOLDAbilityTagRelationshipMapping.h"

bool UFOLDAbilityTagRelationshipMapping::Allows(const FGameplayTagContainer& Tags,
	const FGameplayTagContainer& Owned) const
{
	for (const auto& Rule : Rules)
	{
		if (Tags.HasTag(Rule.AbilityTag) && (!Owned.HasAll(Rule.Required) || Owned.HasAny(Rule.BlockedBy))) return false;
	}
	return true;
}

void UFOLDAbilityTagRelationshipMapping::Expand(const FGameplayTagContainer& Tags,
	FGameplayTagContainer& Blocks, FGameplayTagContainer& Cancels) const
{
	for (const auto& Rule : Rules)
	{
		if (!Tags.HasTag(Rule.AbilityTag)) continue;
		Blocks.AppendTags(Rule.Blocks);
		Cancels.AppendTags(Rule.Cancels);
	}
}
