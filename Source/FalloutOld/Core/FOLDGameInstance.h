#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "FOLDGameInstance.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
};
