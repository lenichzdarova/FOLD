#pragma once

#include "Combat/FOLDCombatTypes.h"
#include "Contracts/FOLDActionResult.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbility.h"
#include "FOLDGameplayAbilityCombat.generated.h"

class AFOLDCharacter;

UCLASS()
class UFOLDCombatCommand : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FFOLDCombatChoice Choice;

	UPROPERTY()
	TWeakObjectPtr<AFOLDCharacter> Target;

	mutable EFOLDActionResult Result = EFOLDActionResult::Failed;
};

UCLASS()
class FALLOUTOLD_API UFOLDGameplayAbilityCombat : public UFOLDGameplayAbility
{
	GENERATED_BODY()

public:
	UFOLDGameplayAbilityCombat();

protected:
	virtual bool PrepareExecution(const FGameplayEventData* Event) override;
	virtual void ExecuteAbility() override;

private:
	TWeakObjectPtr<const UFOLDCombatCommand> Pending;
};

// Granted only by the active hand. Modes on the same source share this spec.
UCLASS(Abstract, Blueprintable)
class FALLOUTOLD_API UFOLDGameplayAbilityAttack : public UFOLDGameplayAbilityCombat
{
	GENERATED_BODY()
};

UCLASS()
class FALLOUTOLD_API UFOLDGameplayAbilityUnarmedAttack : public UFOLDGameplayAbilityAttack
{
	GENERATED_BODY()

public:
	UFOLDGameplayAbilityUnarmedAttack();
};

UCLASS()
class FALLOUTOLD_API UFOLDGameplayAbilityWeaponAttack : public UFOLDGameplayAbilityAttack
{
	GENERATED_BODY()

public:
	UFOLDGameplayAbilityWeaponAttack();
};
