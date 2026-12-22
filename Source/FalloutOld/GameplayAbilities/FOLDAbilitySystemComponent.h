#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "FOLDAbilitySystemComponent.generated.h"

UCLASS(BlueprintType, meta=(BlueprintSpawnableComponent))
class FALLOUTOLD_API UFOLDAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	void InitializeCharacter(AActor& Character);
};
