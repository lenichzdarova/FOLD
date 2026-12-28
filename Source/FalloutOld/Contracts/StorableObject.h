#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "StorableObject.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UStorableObject : public UInterface
{
	GENERATED_BODY()
};

// Called after the complete world snapshot and role registry have been restored.
class FALLOUTOLD_API IStorableObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent)
	void PostLoadInit();
};
