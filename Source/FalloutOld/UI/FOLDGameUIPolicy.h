#pragma once

#include "CoreMinimal.h"
#include "GameUIManagerSubsystem.h"
#include "GameUIPolicy.h"
#include "FOLDGameUIPolicy.generated.h"

// CommonGame creates the configured policy once per game instance.
UCLASS()
class FALLOUTOLD_API UFOLDUIManagerSubsystem : public UGameUIManagerSubsystem
{
	GENERATED_BODY()
};

UCLASS()
class FALLOUTOLD_API UFOLDGameUIPolicy : public UGameUIPolicy
{
	GENERATED_BODY()

public:
	UFOLDGameUIPolicy();
};
