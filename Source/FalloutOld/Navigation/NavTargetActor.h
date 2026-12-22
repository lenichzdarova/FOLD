#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "NavTargetActor.generated.h"

// BP_container still implements this interface at /Script/FalloutOld.NavTargetActor.
UINTERFACE(BlueprintType)
class FALLOUTOLD_API UNavTargetActor : public UInterface
{
	GENERATED_BODY()
};

class FALLOUTOLD_API INavTargetActor
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category="Navigation")
	bool IsCellCenterOriented();
};
