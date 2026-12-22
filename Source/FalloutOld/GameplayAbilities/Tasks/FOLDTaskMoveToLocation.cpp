#include "GameplayAbilities/Tasks/FOLDTaskMoveToLocation.h"

UFOLDTaskMoveToLocation* UFOLDTaskMoveToLocation::Create(UGameplayAbility* OwnerAbility, const FVector& Destination)
{
	auto* Task = NewAbilityTask<UFOLDTaskMoveToLocation>(OwnerAbility);
	Task->MoveRequest = FAIMoveRequest(Destination);
	return Task;
}
