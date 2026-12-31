#include "GameplayAbilities/Abilities/FOLDGameplayAbilityInteract.h"

#include "Core/FOLDGameplayTags.h"
#include "Actions/FOLDActionComponent.h"
#include "GameplayAbilities/Tasks/FOLDTaskMoveToActor.h"

UFOLDGameplayAbilityInteract::UFOLDGameplayAbilityInteract()
{
	bRetriggerInstancedAbility = true;
	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = FOLDTags::Interact;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
	SetAssetTags(FGameplayTagContainer(Trigger.TriggerTag));
}

bool UFOLDGameplayAbilityInteract::PrepareExecution(const FGameplayEventData* Event)
{
	const FHitResult* Hit = GetTargetHit(Event);
	if (!Hit || !Hit->bBlockingHit || !IsValid(Hit->GetActor())) return false;
	Query.Interactor = GetAvatarActorFromActorInfo();
	Query.Hit = *Hit;
	if (const auto* Request = Cast<UFOLDInteractionRequest>(Event->OptionalObject.Get()))
	{
		if (Request->CommandID.IsValid())
		{
			const auto* Actions = Query.Interactor->FindComponentByClass<UFOLDActionComponent>();
			if (!Actions || Actions->GetActiveID() != Request->CommandID) return false;
			Selected = Request->Selection;
			return true;
		}
		return FOLDInteraction::Resolve(Query, Request->Selection, Selected);
	}
	const auto Options = FOLDInteraction::Gather(Query);
	if (Options.IsEmpty()) return false;
	Selected = Options[0];
	return true;
}

void UFOLDGameplayAbilityInteract::ExecuteAbility()
{
	if (FOLDInteraction::InReach(Query, Selected.Range))
	{
		OnMoveTaskEnd(true);
		return;
	}
	auto* Move = UFOLDTaskMoveToActor::Create(this, Query.Hit.GetActor(), Selected.Range);
	Move->OnFinished.BindUObject(this, &UFOLDGameplayAbilityInteract::OnMoveTaskEnd);
	Move->ReadyForActivation();
}

void UFOLDGameplayAbilityInteract::OnMoveTaskEnd(bool bSuccess)
{
	auto* Avatar = GetAvatarActorFromActorInfo();
	auto* Actions = Avatar ? Avatar->FindComponentByClass<UFOLDActionComponent>() : nullptr;
	const auto Handle = GetCurrentAbilitySpecHandle();
	const bool bManaged = Actions && Actions->OwnsAbility(Handle);
	if (!bSuccess && bManaged) Actions->MarkPathFailure(Handle);

	// Direct GAS events from older Blueprints have no command completion listener.
	auto FinishedQuery = MoveTemp(Query);
	auto FinishedChoice = MoveTemp(Selected);
	Query = {};
	Selected = {};
	FinishExecution(bSuccess);
	if (bSuccess && !bManaged) FOLDInteraction::Execute(FinishedQuery, FinishedChoice);
}
