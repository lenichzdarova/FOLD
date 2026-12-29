#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/DataAsset.h"
#include "InputConfig.generated.h"

UCLASS(Blueprintable, BlueprintType)
class FALLOUTOLD_API UInputConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	const UInputAction* FindAction(FGameplayTag Tag) const { return InputActions.FindRef(Tag).Get(); }

	UPROPERTY(EditDefaultsOnly, Category="Input")
	TObjectPtr<UInputMappingContext> InputMappingContext;

	UPROPERTY(EditDefaultsOnly, Category="Input", meta=(Categories="Input"))
	TMap<FGameplayTag, TObjectPtr<UInputAction>> InputActions;
};
