#include "GameplayAbilities/Abilities/FOLDGameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"

UFOLDGameplayAbility::UFOLDGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

const FHitResult* UFOLDGameplayAbility::GetTargetHit(const FGameplayEventData* Event)
{
	const auto* Data = Event && Event->TargetData.Num() ? Event->TargetData.Get(0) : nullptr;
	return Data ? Data->GetHitResult() : nullptr;
}

void UFOLDGameplayAbility::ActivateAbility(FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	// Commit applies the configured GAS cost and cooldown only after target validation.
	if (!PrepareExecution(TriggerEventData) || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		FinishExecution(false);
		return;
	}
	if (IsActive()) ExecuteAbility();
}

void UFOLDGameplayAbility::ExecuteAbility()
{
	FinishExecution(false);
}

void UFOLDGameplayAbility::FinishExecution(bool bSuccess)
{
	if (IsActive())
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), false, !bSuccess);
	}
}

bool UFOLDGameplayAbility::DoesAbilitySatisfyTagRequirements(const UAbilitySystemComponent& ASC,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::DoesAbilitySatisfyTagRequirements(ASC, SourceTags, TargetTags, OptionalRelevantTags)) return false;
	const auto* Component = Cast<UFOLDAbilitySystemComponent>(&ASC);
	if (!Component || !Component->Relationships) return true;
	FGameplayTagContainer Owned;
	ASC.GetOwnedGameplayTags(Owned);
	return Component->Relationships->Allows(GetAssetTags(), Owned);
}

bool UFOLDGameplayAbility::BuildCostPlan(FFOLDCostPlan& Plan) const
{
	for (const auto& Cost : AdditionalCosts)
	{
		if (!Cost || !Cost->Accumulate(Plan)) return false;
	}
	return true;
}

bool UFOLDGameplayAbility::CheckCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags)) return false;
	FFOLDCostPlan Plan;
	return ActorInfo->AbilitySystemComponent.IsValid() && BuildCostPlan(Plan)
		&& Plan.CanAfford(*ActorInfo->AbilitySystemComponent.Get(), OptionalRelevantTags);
}

void UFOLDGameplayAbility::ApplyCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo) const
{
	FFOLDCostPlan Plan;
	if (!ActorInfo->AbilitySystemComponent.IsValid() || !BuildCostPlan(Plan)) return;
	Plan.Spend(*ActorInfo->AbilitySystemComponent.Get());
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
}
