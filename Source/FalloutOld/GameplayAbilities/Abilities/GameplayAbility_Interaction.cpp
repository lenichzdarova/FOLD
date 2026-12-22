#include "Abilities/GameplayAbility_Interaction.h"

#include "FOLDGameplayTags.h"
#include "Tasks/GameplayTask_MoveToActor.h"
#include "Interaction/InteractableActorComponent.h"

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
	if (!Hit || !Hit->bBlockingHit || !IsValid(GetAvatarActorFromActorInfo())) return false;
	Target = Hit->GetActor();
	return Target.IsValid() && IsValid(Target->FindComponentByClass<UInteractableActorComponent>());
}

void UGameplayAbility_Interaction::ExecuteAbility()
{
	auto* Move = UGameplayTask_MoveToActor::Create(this, Target.Get());
	Move->OnFinished.BindUObject(this, &UGameplayAbility_Interaction::OnMoveTaskEnd);
	Move->ReadyForActivation();
}

void UGameplayAbility_Interaction::OnMoveTaskEnd(bool bSuccess)
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	auto* Component = Target.IsValid() ? Target->FindComponentByClass<UInteractableActorComponent>() : nullptr;
	if (!bSuccess || !IsValid(Component) || !IsValid(Avatar))
	{
		FinishExecution(false);
		return;
	}
	// Finish before Interact, which may change maps or start another ability.
	FinishExecution(true);
	if (IsValid(Component) && IsValid(Avatar)) Component->Interact(Avatar);
}
