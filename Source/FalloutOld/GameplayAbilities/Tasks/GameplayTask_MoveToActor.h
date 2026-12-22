#pragma once

#include "Tasks/FOLDTaskBase.h"
#include "GameplayTask_MoveToActor.generated.h"

UCLASS()
class FALLOUTOLD_API UGameplayTask_MoveToActor : public UFOLDTaskBase
{
	GENERATED_BODY()

public:
	static UGameplayTask_MoveToActor* Create(UGameplayAbility* OwnerAbility, AActor* Target, float Range);
};
