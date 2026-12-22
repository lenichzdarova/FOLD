#include "GameplayAbilities/Tasks/FOLDTaskMoveToActor.h"

UFOLDTaskMoveToActor* UFOLDTaskMoveToActor::Create(UGameplayAbility* OwnerAbility, AActor* Target, float Range)
{
	auto* Task = NewAbilityTask<UFOLDTaskMoveToActor>(OwnerAbility);
	Task->MoveRequest = FAIMoveRequest(Target);
	Task->InteractionRange = Range;
	return Task;
}
