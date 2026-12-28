#pragma once

#include "Combat/FOLDCombatTypes.h"
#include "Contracts/FOLDActionResult.h"
#include "Combat/FOLDCombatMath.h"

class AFOLDCharacter;
class UFOLDCombatSubsystem;
class UFOLDCombatLog;
struct FFOLDCombatEvent;

struct FFOLDCombatPlan
{
	EFOLDActionResult Build(const UFOLDCombatSubsystem& Combat, AFOLDCharacter& Source, AFOLDCharacter* Target,
		const FFOLDCombatChoice& Choice);
	bool Apply(AFOLDCharacter& Source, AFOLDCharacter* Target, UFOLDCombatLog* Journal, int32 Round) const;

	int32 Cost = 0;
	int32 Chance = 0;
	int32 ExpectedDamage = 0;
	FFOLDCombatChoice Command;
	UFOLDItemInstance* Weapon = nullptr;

private:
	void Calculate(const AFOLDCharacter& Source, const AFOLDCharacter& Target, int32 Distance);
	bool ResolveAttack(AFOLDCharacter& Source, AFOLDCharacter& Target, FFOLDCombatEvent& Event) const;
	FFOLDAttackMode Mode;
	FOLDCombat::FFactors Factors;
};
