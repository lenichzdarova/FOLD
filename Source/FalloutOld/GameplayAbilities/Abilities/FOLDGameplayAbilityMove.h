#pragma once

#include "GameplayAbilities/Abilities/FOLDGameplayAbility.h"
#include "FOLDGameplayAbilityMove.generated.h"

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDGameplayAbilityMove : public UFOLDGameplayAbility
{
	GENERATED_BODY()

public:
	UFOLDGameplayAbilityMove();

protected:
	virtual bool PaysPerStep() const override final { return true; }
	virtual bool PrepareExecution(const FGameplayEventData* Event) override;
	virtual void ExecuteAbility() override;

private:
	void OnMoveTaskEnd(bool bSuccess);
	FVector Destination = FVector::ZeroVector;
};
