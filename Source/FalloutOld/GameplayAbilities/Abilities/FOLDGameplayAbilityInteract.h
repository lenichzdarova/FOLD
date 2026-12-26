#pragma once

#include "GameplayAbilities/Abilities/FOLDGameplayAbility.h"
#include "Mechanics/Interaction/FOLDInteraction.h"
#include "FOLDGameplayAbilityInteract.generated.h"

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDGameplayAbilityInteract : public UFOLDGameplayAbility
{
	GENERATED_BODY()

public:
	UFOLDGameplayAbilityInteract();

protected:
	virtual bool PaysPerStep() const override final { return true; }
	virtual bool PrepareExecution(const FGameplayEventData* Event) override;
	virtual void ExecuteAbility() override;

private:
	void OnMoveTaskEnd(bool bSuccess);

	UPROPERTY(Transient)
	FFOLDInteractionQuery Query;

	UPROPERTY(Transient)
	FFOLDInteractionOption Selected;
};
