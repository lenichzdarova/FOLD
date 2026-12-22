#include "Abilities/FOLD_GameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Attributes/ActionPointsAttributeSet.h"

UFOLD_GameplayAbility::UFOLD_GameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

const FHitResult* UFOLD_GameplayAbility::GetTargetHit(const FGameplayEventData* Event)
{
	const auto* Data = Event && Event->TargetData.Num() ? Event->TargetData.Get(0) : nullptr;
	return Data ? Data->GetHitResult() : nullptr;
}

void UFOLD_GameplayAbility::ActivateAbility(FGameplayAbilitySpecHandle Handle,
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

void UFOLD_GameplayAbility::ExecuteAbility()
{
	FinishExecution(false);
}

void UFOLD_GameplayAbility::FinishExecution(bool bSuccess)
{
	if (IsActive())
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), false, !bSuccess);
	}
}

bool UFOLD_GameplayAbility::CheckCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags)) return false;
	if (ActionPointCost <= 0) return true;
	const auto* ASC = ActorInfo->AbilitySystemComponent.Get();
	const auto* Points = ASC ? ASC->GetSet<UActionPointsAttributeSet>() : nullptr;
	return Points && Points->GetCurrentPoints() >= ActionPointCost &&
		ASC->GetNumericAttributeBase(UActionPointsAttributeSet::GetCurrentPointsAttribute()) >= ActionPointCost;
}

void UFOLD_GameplayAbility::ApplyCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo) const
{
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
	if (ActionPointCost > 0 && ActorInfo->AbilitySystemComponent.IsValid())
	{
		ActorInfo->AbilitySystemComponent->ApplyModToAttribute(UActionPointsAttributeSet::GetCurrentPointsAttribute(),
			EGameplayModOp::Additive, -static_cast<float>(ActionPointCost));
	}
}
