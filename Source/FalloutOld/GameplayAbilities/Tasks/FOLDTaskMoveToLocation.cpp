#include "GameplayAbilities/Tasks/FOLDTaskMoveToLocation.h"

UFOLDTaskMoveToLocation* UFOLDTaskMoveToLocation::Create(UGameplayAbility* OwnerAbility, const FVector& Destination)
{
	auto* Task = NewAbilityTask<UFOLDTaskMoveToLocation>(OwnerAbility);
	Task->MoveRequest = FAIMoveRequest(Destination);
	Task->MoveRequest.SetAcceptanceRadius(1.f);
	Task->MoveRequest.SetReachTestIncludesAgentRadius(false);
	return Task;
}
