#include "Tasks/GameplayTask_MoveToActor.h"

UGameplayTask_MoveToActor* UGameplayTask_MoveToActor::Create(UGameplayAbility* OwnerAbility, AActor* Target)
{
	auto* Task = NewAbilityTask<UGameplayTask_MoveToActor>(OwnerAbility);
	Task->MoveRequest = FAIMoveRequest(Target);
	Task->MoveRequest.SetAcceptanceRadius(50.f);
	Task->MoveRequest.SetReachTestIncludesAgentRadius(true);
	return Task;
}
