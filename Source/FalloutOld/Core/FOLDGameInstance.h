#pragma once

#include "CoreMinimal.h"
#include "CommonGameInstance.h"
#include "FOLDGameInstance.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDGameInstance : public UCommonGameInstance
{
	GENERATED_BODY()

public:
	explicit UFOLDGameInstance(const FObjectInitializer& Initializer);
	virtual void Init() override;
};
