#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "FOLDGameplayAbility.generated.h"

UCLASS(Abstract)
class FALLOUTOLD_API UFOLDGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UFOLDGameplayAbility();

protected:
	UPROPERTY(EditDefaultsOnly, Instanced, Category="Costs")
	TArray<TObjectPtr<UFOLDAbilityCost>> AdditionalCosts;

	bool BuildCostPlan(FFOLDCostPlan& Plan) const;
	virtual bool DoesAbilitySatisfyTagRequirements(const UAbilitySystemComponent& ASC,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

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
