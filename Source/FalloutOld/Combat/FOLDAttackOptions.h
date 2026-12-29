#pragma once

#include "CoreMinimal.h"
#include "Combat/FOLDCombatTypes.h"

class AFOLDCharacter;
class UFOLDGameplayAbilityAttack;

// Borrowed modes for one query. Rebuild before execution, never store across frames.
struct FALLOUTOLD_API FFOLDAttackOptions
{
	explicit FFOLDAttackOptions(const AFOLDCharacter& Actor);

	const FFOLDAttackMode* Find(EFOLDCombatAction Action) const;
	TConstArrayView<const FFOLDAttackMode*> Modes() const { return Available; }
	UObject* Source() const { return AbilitySource; }
	TSubclassOf<UFOLDGameplayAbilityAttack> Ability() const { return AttackAbility; }

private:
	TArray<const FFOLDAttackMode*, TInlineAllocator<6>> Available;
	const FFOLDAttackMode* DefaultMode = nullptr;
	UObject* AbilitySource = nullptr;
	TSubclassOf<UFOLDGameplayAbilityAttack> AttackAbility;
};
