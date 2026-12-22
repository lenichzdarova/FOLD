#include "GameplayAbilities/Abilities/FOLDGameplayAbilityMove.h"

#include "Core/FOLDGameplayTags.h"
#include "Actions/FOLDActionComponent.h"
#include "GameplayAbilities/Tasks/FOLDTaskMoveToLocation.h"

UFOLDGameplayAbilityMove::UFOLDGameplayAbilityMove()
{
	bRetriggerInstancedAbility = true;
	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = FOLDTags::MoveToLocation;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
	SetAssetTags(FGameplayTagContainer(Trigger.TriggerTag));
}

bool UFOLDGameplayAbilityMove::PrepareExecution(const FGameplayEventData* Event)
{
	const FHitResult* Hit = GetTargetHit(Event);
	if (!Hit || !Hit->bBlockingHit || !IsValid(GetAvatarActorFromActorInfo())) return false;
	Destination = Hit->Location;
	return !Destination.ContainsNaN();
}

void UFOLDGameplayAbilityMove::ExecuteAbility()
{
	auto* Move = UFOLDTaskMoveToLocation::Create(this, Destination);
	Move->OnFinished.BindUObject(this, &UFOLDGameplayAbilityMove::OnMoveTaskEnd);
	Move->ReadyForActivation();
}

void UFOLDGameplayAbilityMove::OnMoveTaskEnd(bool bSuccess)
{
	if (!bSuccess)
	{
		if (auto* Avatar = GetAvatarActorFromActorInfo())
		{
			if (auto* Actions = Avatar->FindComponentByClass<UFOLDActionComponent>())
				Actions->MarkPathFailure(GetCurrentAbilitySpecHandle());
		}
	}
	FinishExecution(bSuccess);
}
