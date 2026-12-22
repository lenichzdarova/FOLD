#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "FOLD_GameplayAbility.generated.h"

UCLASS(Abstract)
class FALLOUTOLD_API UFOLD_GameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UFOLD_GameplayAbility();

protected:
	// Additional flat cost. Walking distance is not a flat cost.
	UPROPERTY(EditDefaultsOnly, Category="Costs", meta=(ClampMin="0"))
	int32 ActionPointCost = 0;

	virtual bool CheckCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo) const override;

	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override final;
	virtual bool PrepareExecution(const FGameplayEventData* Event) { return true; }
	virtual void ExecuteAbility();
	void FinishExecution(bool bSuccess);
	static const FHitResult* GetTargetHit(const FGameplayEventData* Event);
};
