#pragma once

#include "Tasks/FOLDTaskBase.h"
#include "GameplayTask_MoveToLocation.generated.h"

UCLASS()
class FALLOUTOLD_API UGameplayTask_MoveToLocation : public UFOLDTaskBase
{
	GENERATED_BODY()

public:
	static UGameplayTask_MoveToLocation* Create(UGameplayAbility* OwnerAbility, const FVector& Destination);
};
