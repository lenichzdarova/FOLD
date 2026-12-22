#pragma once

#include "GameplayAbilities/Tasks/FOLDTaskBase.h"
#include "FOLDTaskMoveToActor.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDTaskMoveToActor : public UFOLDTaskBase
{
	GENERATED_BODY()

public:
	static UFOLDTaskMoveToActor* Create(UGameplayAbility* OwnerAbility, AActor* Target, float Range);
};
