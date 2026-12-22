#include "FOLDInteractionAbilities.h"

#include "CursorContextComponent.h"
#include "Doors/DoorBase.h"
#include "FOLDGameplayTags.h"
#include "Interactable.h"
#include "Kismet/GameplayStatics.h"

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
	auto* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	auto* Cursor = PC ? PC->FindComponentByClass<UCursorContextComponent>() : nullptr;
	if (Cursor) Cursor->ShowNotice(Message);
	FinishExecution(Cursor != nullptr);
}

bool UFOLDDoorInteraction::PrepareExecution(const FGameplayEventData* Event)
{
	auto* Door = Cast<ADoorBase>(GetAvatarActorFromActorInfo());
	if (!Event || !Door || Event->Target.Get() != Door || Door->IsMoving()) return false;
	bOpen = Event->EventTag == FOLDTags::OpenDoor.GetTag();
	return (bOpen || Event->EventTag == FOLDTags::CloseDoor.GetTag()) && bOpen != Door->IsOpen();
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
