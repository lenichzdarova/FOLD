#include "Character/FOLDAdvancement.h"

bool FFOLDAdvancement::IsValid() const
{
	if (ExperienceStep < 1 || LevelCap < 2 || LevelCap > 1000 || Threshold(LevelCap) > MAX_int32
		|| PerkInterval < 1 || BaseHealthGain < 0 || EnduranceDivisor < 1
		|| BaseSkillPoints < 0 || PointsPerIntelligence < 0 || SkillCostLimits.IsEmpty()) return false;
	if ((int64(BaseSkillPoints) + 10LL * PointsPerIntelligence) * LevelCap > MAX_int32
		|| (int64(BaseHealthGain) + 10 / EnduranceDivisor) * LevelCap > MAX_int32) return false;

	int32 Previous = 0;
	for (int32 Limit : SkillCostLimits)
	{
		if (Limit <= Previous || Limit > 10000) return false;
		Previous = Limit;
	}
	return MaxTaggedSkills >= 0 && TaggedBonus >= 0 && TaggedBonus <= Previous && TaggedIncrement >= 1 && TaggedIncrement <= Previous;
}

int64 FFOLDAdvancement::Threshold(int32 Level) const
{
	return int64(ExperienceStep) * Level * (Level - 1) / 2;
}

int32 FFOLDAdvancement::LevelAt(int32 Experience) const
{
	// Integer search keeps the threshold inclusive without floating-point rounding.
	int32 Low = 1;
	int32 High = FMath::Clamp(LevelCap, 1, 1000);
	while (Low < High)
	{
		const int32 Middle = Low + (High - Low + 1) / 2;
		if (Threshold(Middle) <= Experience) Low = Middle;
		else High = Middle - 1;
	}
	return Low;
}

int32 FFOLDAdvancement::PointsPerLevel(int32 Intelligence) const
{
	return BaseSkillPoints + Intelligence * PointsPerIntelligence;
}

int32 FFOLDAdvancement::HealthPerLevel(int32 Endurance) const
{
	return BaseHealthGain + Endurance / EnduranceDivisor;
}

int32 FFOLDAdvancement::TrainingPrice(int32 Rank) const
{
	if (Rank < 0) return 0;
	for (int32 Index = 0; Index < SkillCostLimits.Num(); ++Index)
	{
		if (Rank < SkillCostLimits[Index]) return Index + 1;
	}
	return 0;
}

int32 FFOLDAdvancement::TrainingCost(int32 Start, int32 Final, bool bTagged) const
{
	if (Start < 0 || Final < Start || Final > SkillCap() || TaggedIncrement < 1) return INDEX_NONE;
	const int32 Increment = bTagged ? TaggedIncrement : 1;
	if (Final != SkillCap() && (Final - Start) % Increment != 0) return INDEX_NONE;

	// Count purchases per price band, including a tagged step crossing a boundary.
	int32 Cost = 0;
	int32 Rank = Start;
	for (int32 Index = 0; Index < SkillCostLimits.Num() && Rank < Final; ++Index)
	{
		const int32 Limit = FMath::Min(Final, SkillCostLimits[Index]);
		if (Rank >= Limit) continue;
		const int32 Purchases = (Limit - Rank + Increment - 1) / Increment;
		Cost += Purchases * (Index + 1);
		Rank += Purchases * Increment;
	}
	return Cost;
}
