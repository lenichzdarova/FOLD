#include "Abilities/GameplayAbility_Interaction.h"

#include "FOLDGameplayTags.h"
#include "Tasks/GameplayTask_MoveToActor.h"

UGameplayAbility_Interaction::UGameplayAbility_Interaction()
{
	bRetriggerInstancedAbility = true;
	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = FOLDTags::Interact;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

bool UGameplayAbility_Interaction::PrepareExecution(const FGameplayEventData* Event)
{
	const FHitResult* Hit = GetTargetHit(Event);
	if (!Hit || !Hit->bBlockingHit || !IsValid(Hit->GetActor())) return false;
	Query.Interactor = GetAvatarActorFromActorInfo();
	Query.Hit = *Hit;
	if (const auto* Request = Cast<UFOLDInteractionRequest>(Event->OptionalObject.Get()))
	{
		return FOLDInteraction::Resolve(Query, Request->Selection, Selected);
	}
	const auto Options = FOLDInteraction::Gather(Query);
	if (Options.IsEmpty()) return false;
	Selected = Options[0];
	return true;
}

void UGameplayAbility_Interaction::ExecuteAbility()
{
	if (FOLDInteraction::InReach(Query, Selected.Range))
	{
		OnMoveTaskEnd(true);
		return;
	}
	auto* Move = UGameplayTask_MoveToActor::Create(this, Query.Hit.GetActor(), Selected.Range);
	Move->OnFinished.BindUObject(this, &UGameplayAbility_Interaction::OnMoveTaskEnd);
	Move->ReadyForActivation();
}

void UGameplayAbility_Interaction::OnMoveTaskEnd(bool bSuccess)
{
	// An action may destroy its target, start another command or change levels.
	const FFOLDInteractionQuery Pending = Query;
	const FFOLDInteractionOption Choice = Selected;
	Query = {};
	Selected = {};
	FinishExecution(bSuccess);
	if (bSuccess) FOLDInteraction::Execute(Pending, Choice);
}
