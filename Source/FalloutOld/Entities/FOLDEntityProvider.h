#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "FOLDEntityProvider.generated.h"

class UFOLDEntityInstance;

UINTERFACE(BlueprintType, meta=(CannotImplementInterfaceInBlueprint))
class FALLOUTOLD_API UFOLDEntityProvider : public UInterface
{
	GENERATED_BODY()
};

class FALLOUTOLD_API IFOLDEntityProvider
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Entity")
	virtual UFOLDEntityInstance* GetEntityInstance() const = 0;

	static UFOLDEntityInstance* Find(const UObject* Object);
};
