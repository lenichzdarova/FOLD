#include "GameplayAbilities/Abilities/FOLDGameplayAbility.h"

#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "Core/FOLDGameplayTags.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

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
	TGuardValue<bool> CostGuard(bCostFailed, false);
	if (!PrepareExecution(TriggerEventData) || !CommitAbility(Handle, ActorInfo, ActivationInfo) || bCostFailed)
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

bool UFOLDGameplayAbility::BuildCostPlan(FFOLDCostPlan& Plan, const UAbilitySystemComponent* ASC, FString* Error) const
{
	auto Reject = [this, Error](const TCHAR* Reason)
	{
		if (Error) *Error = FString::Printf(TEXT("%s: %s"), *GetPathName(), Reason);
		return false;
	};

	if (!FFOLDCostPlan::SupportsCostEffect(GetCostGameplayEffect()))
		return Reject(TEXT("Move action point costs from Cost Gameplay Effect to AdditionalCosts"));

	for (int32 Index = 0; Index < AdditionalCosts.Num(); ++Index)
	{
		const auto& Cost = AdditionalCosts[Index];
		if (!IsValid(Cost.Get()) || !Cost->Accumulate(Plan))
		{
			if (Error) *Error = FString::Printf(TEXT("%s: invalid AdditionalCosts[%d]"), *GetPathName(), Index);
			return false;
		}
	}
	if (PaysPerStep() && Plan.ActionPoints != 0)
		return Reject(TEXT("Movement already spends action points per cell"));

	// In exploration an action can still consume items or ammunition.
	if (ASC && ASC->HasMatchingGameplayTag(FOLDTags::ModeExploration)) Plan.ActionPoints = 0;
	return true;
}

bool UFOLDGameplayAbility::ValidateCosts(FString& OutError) const
{
	OutError.Reset();
	FFOLDCostPlan Plan;
	return BuildCostPlan(Plan, nullptr, &OutError);
}

#if WITH_EDITOR
EDataValidationResult UFOLDGameplayAbility::IsDataValid(FDataValidationContext& Context) const
{
	const auto Result = Super::IsDataValid(Context);
	FString Error;
	if (!ValidateCosts(Error))
	{
		Context.AddError(FText::FromString(Error));
		return EDataValidationResult::Invalid;
	}
	return CombineDataValidationResults(Result, EDataValidationResult::Valid);
}
#endif

bool UFOLDGameplayAbility::CheckCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	const auto* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	FFOLDCostPlan Plan;
	return ASC && BuildCostPlan(Plan, ASC) && Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags)
		&& Plan.CanAfford(*ASC, OptionalRelevantTags);
}

void UFOLDGameplayAbility::ApplyCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo) const
{
	auto* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	FFOLDCostPlan Plan;
	if (!ASC || !BuildCostPlan(Plan, ASC) || !Plan.TrySpend(*ASC))
	{
		bCostFailed = true;
		return;
	}
	if (ActorInfo->AbilitySystemComponent.IsValid()) Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
}
