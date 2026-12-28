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
