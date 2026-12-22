#pragma once

#include "GameplayAbilities/Tasks/FOLDTaskBase.h"
#include "FOLDTaskMoveToLocation.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDTaskMoveToLocation : public UFOLDTaskBase
{
	GENERATED_BODY()

public:
	static UFOLDTaskMoveToLocation* Create(UGameplayAbility* OwnerAbility, const FVector& Destination);
};
