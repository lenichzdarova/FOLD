#pragma once

#include "Abilities/FOLD_GameplayAbility.h"
#include "GameplayAbility_Interaction.generated.h"

UCLASS(BlueprintType)
class FALLOUTOLD_API UGameplayAbility_Interaction : public UFOLD_GameplayAbility
{
	GENERATED_BODY()

public:
	UGameplayAbility_Interaction();

protected:
	virtual bool PrepareExecution(const FGameplayEventData* Event) override;
	virtual void ExecuteAbility() override;

private:
	void OnMoveTaskEnd(bool bSuccess);
	TWeakObjectPtr<AActor> Target;
};
