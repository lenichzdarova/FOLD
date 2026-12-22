#include "GameplayAbilities/Tasks/FOLDTaskMoveToActor.h"

UFOLDTaskMoveToActor* UFOLDTaskMoveToActor::Create(UGameplayAbility* OwnerAbility, AActor* Target, float Range)
{
	auto* Task = NewAbilityTask<UFOLDTaskMoveToActor>(OwnerAbility);
	Task->MoveRequest = FAIMoveRequest(Target);
	Task->MoveRequest.SetAcceptanceRadius(FMath::Max(1.f, Range * 0.6f));
	Task->MoveRequest.SetReachTestIncludesAgentRadius(false);
	return Task;
}
