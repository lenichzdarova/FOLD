#include "Combat/FOLDCombatRules.h"

int32 UFOLDCombatFormula::Chance(const FOLDCombat::FFactors& Input, const FOLDCombat::FWeights& Rules) const
{
	return FOLDCombat::Chance(Input, Rules);
}

FOLDCombat::FOutcome UFOLDCombatFormula::Resolve(const FOLDCombat::FFactors& Input, const FOLDCombat::FWeights& Rules,
	int32 HitRoll, int32 CriticalRoll, int32 Damage) const
{
	return FOLDCombat::Resolve(Input, Rules, HitRoll, CriticalRoll, Damage);
}

FOLDCombat::FWeights UFOLDCombatRules::Weights() const
{
	return {MinimumChance, MaximumChance, DistancePenalty, StrengthPenalty, CriticalPercent, FailureRisk};
}

const UFOLDCombatFormula& UFOLDCombatRules::Calculator() const
{
	return Formula ? *Formula.GetDefaultObject() : *GetDefault<UFOLDCombatFormula>();
}
