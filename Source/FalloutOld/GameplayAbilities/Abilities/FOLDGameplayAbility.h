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

	bool ValidateCosts(FString& OutError) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

protected:
	UPROPERTY(EditDefaultsOnly, Instanced, Category="Costs")
	TArray<TObjectPtr<UFOLDAbilityCost>> AdditionalCosts;

	// Movement tasks pay on arrival at each cell, never at activation.
	virtual bool PaysPerStep() const { return false; }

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

private:
	friend class FFOLDCostConfigurationTest;
	bool BuildCostPlan(FFOLDCostPlan& Plan, const UAbilitySystemComponent* ASC, FString* Error = nullptr) const;

	// GAS ApplyCost returns void. Track a late refusal only for the current activation.
	mutable bool bCostFailed = false;
};
