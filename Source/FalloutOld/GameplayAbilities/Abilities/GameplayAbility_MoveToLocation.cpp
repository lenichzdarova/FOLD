#include "Abilities/GameplayAbility_MoveToLocation.h"

#include "FOLDGameplayTags.h"
#include "Tasks/GameplayTask_MoveToLocation.h"

UGameplayAbility_MoveToLocation::UGameplayAbility_MoveToLocation()
{
	bRetriggerInstancedAbility = true;
	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = FOLDTags::MoveToLocation;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

bool UGameplayAbility_MoveToLocation::PrepareExecution(const FGameplayEventData* Event)
{
	const FHitResult* Hit = GetTargetHit(Event);
	if (!Hit || !Hit->bBlockingHit || !IsValid(GetAvatarActorFromActorInfo())) return false;
	Destination = Hit->Location;
	return !Destination.ContainsNaN();
}

void UGameplayAbility_MoveToLocation::ExecuteAbility()
{
	auto* Move = UGameplayTask_MoveToLocation::Create(this, Destination);
	Move->OnFinished.BindUObject(this, &UGameplayAbility_MoveToLocation::OnMoveTaskEnd);
	Move->ReadyForActivation();
}

void UGameplayAbility_MoveToLocation::OnMoveTaskEnd(bool bSuccess)
{
	FinishExecution(bSuccess);
}
