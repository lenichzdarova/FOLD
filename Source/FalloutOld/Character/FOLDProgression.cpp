#include "Character/FOLDProgression.h"

bool FFOLDAttributes::IsValid() const
{
	for (int32 Value : { Strength, Perception, Endurance, Charisma, Intelligence, Agility, Luck })
	{
		if (Value < 1 || Value > 10) return false;
	}
	return true;
}

int32 FFOLDProgression::Level() const
{
	return 1 + Experience / 1000;
}

bool FFOLDProgression::IsValid() const
{
	if (!Attributes.IsValid() || Experience < 0 || SkillPoints < 0 || Perks.Num() > Level() / 3) return false;
	int64 Spent = SkillPoints;
	for (const auto& Entry : StartingSkills)
	{
		if (Entry.Value < 1 || Entry.Value > Skills.FindRef(Entry.Key)) return false;
		Spent -= Entry.Value;
	}
	for (const auto& Entry : Skills)
	{
		if (!Entry.Key.IsValid() || Entry.Value < 1 || Entry.Value > 100) return false;
		Spent += Entry.Value;
	}
	return Spent == (Level() - 1) * (5 + Attributes.Intelligence);
}

bool FFOLDProgression::GainExperience(int32 Amount)
{
	if (Amount <= 0 || Experience > MAX_int32 - Amount) return false;
	const int32 OldLevel = Level();
	Experience += Amount;
	SkillPoints += (Level() - OldLevel) * (5 + Attributes.Intelligence);
	return true;
}

bool FFOLDProgression::Train(FGameplayTag Skill)
{
	if (!Skill.IsValid() || SkillPoints <= 0 || Skills.FindRef(Skill) >= 100) return false;
	++Skills.FindOrAdd(Skill);
	--SkillPoints;
	return true;
}

bool FFOLDProgression::LearnPerk(FGameplayTag Perk)
{
	if (!Perk.IsValid() || Perks.HasTagExact(Perk) || Perks.Num() >= Level() / 3) return false;
	Perks.AddTag(Perk);
	return true;
}
