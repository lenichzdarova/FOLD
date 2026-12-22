#include "Tasks/GameplayTask_MoveToLocation.h"

UGameplayTask_MoveToLocation* UGameplayTask_MoveToLocation::Create(UGameplayAbility* OwnerAbility, const FVector& Destination)
{
	auto* Task = NewAbilityTask<UGameplayTask_MoveToLocation>(OwnerAbility);
	Task->MoveRequest = FAIMoveRequest(Destination);
	Task->MoveRequest.SetAcceptanceRadius(1.f);
	Task->MoveRequest.SetReachTestIncludesAgentRadius(false);
	return Task;
}
