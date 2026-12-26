#include "Character/FOLDProgressionSettings.h"

int32 FFOLDStatFormula::Evaluate(const FFOLDAttributes& Stats) const
{
	const int64 Sum = int64(Strength) * Stats.Strength
		+ int64(Perception) * Stats.Perception
		+ int64(Endurance) * Stats.Endurance
		+ int64(Charisma) * Stats.Charisma
		+ int64(Intelligence) * Stats.Intelligence
		+ int64(Agility) * Stats.Agility
		+ int64(Luck) * Stats.Luck;
	return static_cast<int32>(FMath::Clamp<int64>(Offset + Sum / FMath::Max(1, Divisor), Minimum, MAX_int32));
}

bool UFOLDProgressionSettings::Initialize(FFOLDProgression& Sheet) const
{
	if (!Advancement.IsValid() || !Sheet.Attributes.IsValid() || Skills.IsEmpty()
		|| Sheet.TaggedSkills.Num() > Advancement.MaxTaggedSkills) return false;
	for (const auto* Formula : {&StartingHealth, &ActionPoints, &Sequence, &ArmorClass, &MeleeDamage,
		&CarryWeight, &HealingRate, &PoisonResistance, &RadiationResistance, &CriticalChance, &CompanionLimit})
	{
		if (Formula->Divisor < 1 || Formula->Minimum < 0) return false;
	}
	if (StartingHealth.Evaluate(Sheet.Attributes) < 1) return false;
	TMap<FGameplayTag, int32> Ranks;
	for (const auto& Formula : Skills)
	{
		const auto Tag = Formula.Skill;
		if (!Tag.IsValid() || Formula.Divisor < 1 || Ranks.Contains(Tag)) return false;
		const int32 Bonus = Sheet.TaggedSkills.HasTagExact(Tag) ? Advancement.TaggedBonus : 0;
		const int64 Rank = int64(Formula.Evaluate(Sheet.Attributes)) + Bonus;
		if (Rank < 0 || Rank > Advancement.SkillCap()) return false;
		Ranks.Add(Tag, static_cast<int32>(Rank));
	}
	for (const auto& Skill : Sheet.TaggedSkills)
	{
		if (!Ranks.Contains(Skill)) return false;
	}
	Sheet.Advancement = Advancement;
	Sheet.StartingSkills = Ranks;
	Sheet.Skills = MoveTemp(Ranks);
	return true;
}

FFOLDCharacterStats UFOLDProgressionSettings::Evaluate(const FFOLDProgression& Sheet,
	const FFOLDAttributes& Effective) const
{
	FFOLDCharacterStats Result;
	Result.Attributes = Effective;
	Result.Skills = Sheet.Skills;
	// Keep creation ranks and training fixed. Only the difference from effective SPECIAL is transient.
	for (const auto& Formula : Skills)
	{
		if (auto* Rank = Result.Skills.Find(Formula.Skill))
		{
			const int64 Adjusted = int64(*Rank) + Formula.Evaluate(Effective) - Formula.Evaluate(Sheet.Attributes);
			*Rank = static_cast<int32>(FMath::Clamp<int64>(Adjusted, 0, Sheet.Advancement.SkillCap()));
		}
	}
	Result.StartingHealth = StartingHealth.Evaluate(Effective);
	Result.ActionPoints = ActionPoints.Evaluate(Effective);
	Result.Sequence = Sequence.Evaluate(Effective);
	Result.ArmorClass = ArmorClass.Evaluate(Effective);
	Result.MeleeDamage = MeleeDamage.Evaluate(Effective);
	Result.CarryWeight = CarryWeight.Evaluate(Effective);
	Result.HealingRate = HealingRate.Evaluate(Effective);
	Result.PoisonResistance = PoisonResistance.Evaluate(Effective);
	Result.RadiationResistance = RadiationResistance.Evaluate(Effective);
	Result.CriticalChance = CriticalChance.Evaluate(Effective);
	Result.CompanionLimit = CompanionLimit.Evaluate(Effective);
	return Result;
}
