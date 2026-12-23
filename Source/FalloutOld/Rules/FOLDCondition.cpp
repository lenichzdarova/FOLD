#include "Rules/FOLDCondition.h"

bool FFOLDCondition::IsConfigured() const
{
	for (const auto& Source : Sources)
	{
		if (!IsValid(Source)) return false;
	}
	return Rules.IsConfigured();
}

void FFOLDCondition::PostSerialize(const FArchive& Archive)
{
	if (!Archive.IsLoading()) return;
	if (Required.IsEmpty() && Forbidden.IsEmpty() && !Skill.IsValid() && !Perk.IsValid() && !Faction.IsValid()) return;

	// The old format required every predicate to pass, with exact tag matching.
	FFOLDRuleGroup Legacy;
	auto Require = [&Legacy](EFOLDValue Source, FGameplayTag Tag, int32 Threshold = 1)
	{
		auto& Check = Legacy.Checks.AddDefaulted_GetRef();
		Check.Source = Source;
		Check.Tag = Tag;
		Check.Threshold = Threshold;
	};
	for (const auto& Tag : Required) Require(EFOLDValue::Fact, Tag);
	for (const auto& Tag : Forbidden)
	{
		Require(EFOLDValue::Fact, Tag, 0);
		Legacy.Checks.Last().Comparison = EFOLDCompare::Equal;
	}
	if (Perk.IsValid()) Require(EFOLDValue::Perk, Perk);
	if (Skill.IsValid()) Require(EFOLDValue::Skill, Rank > 0 ? Skill : FGameplayTag(), Rank);
	if (Faction.IsValid()) Require(EFOLDValue::Reputation, Faction, MinimumReputation);

	if (Rules.Groups.IsEmpty()) Rules.Match = EFOLDMatch::All;
	if (Rules.Match == EFOLDMatch::All) Rules.Groups.Add(MoveTemp(Legacy));
	else
	{
		// A mixed old/new configuration cannot be represented as (A OR B) AND Legacy.
		// An invalid group prevents accidentally widening access.
		Rules.Groups.AddDefaulted();
	}

	Required.Reset();
	Forbidden.Reset();
	Skill = {};
	Perk = {};
	Faction = {};
	Rank = 1;
	MinimumReputation = 0;
}
