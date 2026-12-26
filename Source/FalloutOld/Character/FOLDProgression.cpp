#include "Character/FOLDProgression.h"
#include "Character/FOLDProgressionSettings.h"

int32 FFOLDProgression::AvailablePerks() const
{
	if (Advancement.PerkInterval <= 0) return 0;
	int32 Remaining = Level() / Advancement.PerkInterval;
	for (const auto& Entry : PerkRanks)
	{
		if (!Entry.Key.IsValid() || Entry.Value < 1 || Entry.Value > Remaining) return INDEX_NONE;
		Remaining -= Entry.Value;
	}
	return Remaining;
}

bool FFOLDProgression::IsValid() const
{
	if (!Attributes.IsValid() || !Advancement.IsValid() || Experience < 0 || SkillPoints < 0
		|| TaggedSkills.Num() > Advancement.MaxTaggedSkills || !Perks.IsEmpty()
		|| AvailablePerks() < 0 || StartingSkills.Num() != Skills.Num()) return false;
	for (const auto& Skill : TaggedSkills)
	{
		if (!StartingSkills.Contains(Skill)) return false;
	}

	// Reconstruct the training budget from permanent ranks. Temporary effects never
	// change historical prices, even when they cross a cost boundary.
	int64 Remaining = int64(Level() - 1) * Advancement.PointsPerLevel(Attributes.Intelligence) - SkillPoints;
	for (const auto& Entry : StartingSkills)
	{
		const auto* Final = Skills.Find(Entry.Key);
		if (!Entry.Key.IsValid() || !Final) return false;
		const int32 Cost = Advancement.TrainingCost(Entry.Value, *Final, TaggedSkills.HasTagExact(Entry.Key));
		if (Cost == INDEX_NONE || Cost > Remaining) return false;
		Remaining -= Cost;
	}
	return Remaining == 0;
}

bool FFOLDProgression::GainExperience(int32 Amount)
{
	if (Amount <= 0 || Experience > MAX_int32 - Amount || !IsValid()) return false;
	const int32 Gained = Advancement.LevelAt(Experience + Amount) - Level();
	SkillPoints += Gained * Advancement.PointsPerLevel(Attributes.Intelligence);
	Experience += Amount;
	return true;
}

int32 FFOLDProgression::TrainingPrice(FGameplayTag Skill) const
{
	const auto* Rank = Skills.Find(Skill);
	return Rank && Skill.IsValid() ? Advancement.TrainingPrice(*Rank) : 0;
}

bool FFOLDProgression::Train(FGameplayTag Skill)
{
	const int32 Price = TrainingPrice(Skill);
	if (!Price || SkillPoints < Price || !IsValid()) return false;
	const int32 Increment = TaggedSkills.HasTagExact(Skill) ? Advancement.TaggedIncrement : 1;
	int32& Rank = Skills.FindChecked(Skill);
	Rank = FMath::Min(Rank + Increment, Advancement.SkillCap());
	SkillPoints -= Price;
	return true;
}

bool FFOLDProgression::AddPerkRank(FGameplayTag Perk, int32 RankLimit)
{
	if (!Perk.IsValid() || !IsValid() || AvailablePerks() <= 0 || PerkRanks.FindRef(Perk) >= RankLimit) return false;
	++PerkRanks.FindOrAdd(Perk);
	return true;
}

bool FFOLDProgression::MigrateLegacy()
{
	// Schema 4 used a linear XP scale and a flat price for all ranks through 100.
	if (!Attributes.IsValid() || Experience < 0 || SkillPoints < 0) return false;
	const int32 OldLevel = 1 + Experience / 1000;
	FFOLDProgression Converted;
	if (OldLevel > Converted.Advancement.LevelCap) return false;
	Converted.Attributes = Attributes;
	Converted.Experience = static_cast<int32>(Converted.Advancement.Threshold(OldLevel)) + (Experience % 1000) * OldLevel;
	Converted.SkillPoints = SkillPoints;
	Converted.StartingSkills = StartingSkills;
	Converted.Skills = Skills;
	for (const auto& Entry : Skills)
	{
		if (Entry.Value < 1 || Entry.Value > 100) return false;
		Converted.StartingSkills.FindOrAdd(Entry.Key);
	}
	// Empty legacy skill maps meant "untrained". Add only missing skills.
	FFOLDProgression Defaults;
	Defaults.Attributes = Attributes;
	if (!GetDefault<UFOLDProgressionSettings>()->Initialize(Defaults)) return false;
	for (const auto& Entry : Defaults.Skills)
	{
		if (Converted.Skills.Contains(Entry.Key)) continue;
		Converted.Skills.Add(Entry.Key, Entry.Value);
		Converted.StartingSkills.Add(Entry.Key, Entry.Value);
	}
	for (const auto& Tag : Perks) Converted.PerkRanks.Add(Tag, 1);

	const int32 Extra = (OldLevel - 1) * (Converted.Advancement.PointsPerLevel(Attributes.Intelligence)
		- (5 + Attributes.Intelligence));
	if (SkillPoints > MAX_int32 - Extra) return false;
	Converted.SkillPoints += Extra;
	if (!Converted.IsValid()) return false;
	*this = MoveTemp(Converted);
	return true;
}
