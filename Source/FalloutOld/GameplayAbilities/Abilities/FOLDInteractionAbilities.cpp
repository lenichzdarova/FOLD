#include "GameplayAbilities/Abilities/FOLDInteractionAbilities.h"

#include "Character/FOLDHeroComponent.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayActors/Doors/DoorBase.h"
#include "Core/FOLDGameplayTags.h"
#include "Mechanics/Interaction/Interactable.h"

UFOLDUseInteraction::UFOLDUseInteraction()
{
	SetAssetTags(FGameplayTagContainer(FOLDTags::Use.GetTag()));
}

bool UFOLDUseInteraction::PrepareExecution(const FGameplayEventData* Event)
{
	const auto* Hit = GetTargetHit(Event);
	Target = Hit ? Hit->GetActor() : nullptr;
	return Target.IsValid() && Target->Implements<UInteractable>();
}

void UFOLDUseInteraction::ExecuteAbility()
{
	if (Target.IsValid()) IInteractable::Execute_Interact(Target.Get(), GetAvatarActorFromActorInfo());
	FinishExecution(true);
}

UFOLDInspectInteraction::UFOLDInspectInteraction()
{
	SetAssetTags(FGameplayTagContainer(FOLDTags::Inspect.GetTag()));
}

bool UFOLDInspectInteraction::PrepareExecution(const FGameplayEventData* Event)
{
	const auto* Hit = GetTargetHit(Event);
	const auto* Door = Hit ? Cast<ADoorBase>(Hit->GetActor()) : nullptr;
	if (!IsValid(Door)) return false;
	Message = Door->IsOpen() ? NSLOCTEXT("FOLD", "DoorOpen", "Дверь открыта.")
		: NSLOCTEXT("FOLD", "DoorClosed", "Дверь закрыта.");
	return true;
}

void UFOLDInspectInteraction::ExecuteAbility()
{
	auto* Avatar = GetAvatarActorFromActorInfo();
	auto* Hero = Avatar ? Avatar->FindComponentByClass<UFOLDHeroComponent>() : nullptr;
	if (Hero) Hero->OnNotice.Broadcast(Message);
	FinishExecution(Hero != nullptr);
}

bool UFOLDDoorInteraction::PrepareExecution(const FGameplayEventData* Event)
{
	auto* Door = Cast<ADoorBase>(GetAvatarActorFromActorInfo());
	if (!Event || !Door || Event->Target.Get() != Door || Door->IsMoving()) return false;
	bOpen = Event->EventTag == FOLDTags::OpenDoor.GetTag();
	return (bOpen || Event->EventTag == FOLDTags::CloseDoor.GetTag()) && bOpen != Door->IsOpen()
		&& (!bOpen || Door->CanOpen(Event->Instigator.Get()));
}

void UFOLDDoorInteraction::ExecuteAbility()
{
	auto* Door = Cast<ADoorBase>(GetAvatarActorFromActorInfo());
	if (!IsValid(Door) || Door->IsMoving() || Door->IsOpen() == bOpen)
	{
		FinishExecution(false);
		return;
	}
	if (bOpen) Door->Open();
	else Door->Close();
	FinishExecution(true);
}

bool UFOLDTalkInteraction::PrepareExecution(const FGameplayEventData* Event)
{
	const auto* Hit = GetTargetHit(Event);
	Target = Hit ? Cast<AFOLDCharacter>(Hit->GetActor()) : nullptr;
	auto* System = GetWorld()->GetSubsystem<UFOLDDialogueSubsystem>();
	return System && System->CanTalk(Cast<AFOLDCharacter>(GetAvatarActorFromActorInfo()), Target.Get());
}

void UFOLDTalkInteraction::ExecuteAbility()
{
	auto* System = GetWorld()->GetSubsystem<UFOLDDialogueSubsystem>();
	FinishExecution(System && System->Start(Cast<AFOLDCharacter>(GetAvatarActorFromActorInfo()), Target.Get()));
}
