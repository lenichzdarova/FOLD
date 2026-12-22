#include "Tasks/GameplayTask_MoveToActor.h"

UGameplayTask_MoveToActor* UGameplayTask_MoveToActor::Create(UGameplayAbility* OwnerAbility, AActor* Target, float Range)
{
	auto* Task = NewAbilityTask<UGameplayTask_MoveToActor>(OwnerAbility);
	Task->MoveRequest = FAIMoveRequest(Target);
	Task->MoveRequest.SetAcceptanceRadius(FMath::Max(1.f, Range * 0.6f));
	Task->MoveRequest.SetReachTestIncludesAgentRadius(false);
	return Task;
}
