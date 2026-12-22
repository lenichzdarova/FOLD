#pragma once

#include "Abilities/FOLD_GameplayAbility.h"
#include "GameplayAbility_MoveToLocation.generated.h"

UCLASS(BlueprintType)
class FALLOUTOLD_API UGameplayAbility_MoveToLocation : public UFOLD_GameplayAbility
{
	GENERATED_BODY()

public:
	UGameplayAbility_MoveToLocation();

protected:
	virtual bool PrepareExecution(const FGameplayEventData* Event) override;
	virtual void ExecuteAbility() override;

private:
	void OnMoveTaskEnd(bool bSuccess);
	FVector Destination = FVector::ZeroVector;
};
