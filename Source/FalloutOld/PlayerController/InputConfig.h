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
	UPROPERTY(EditDefaultsOnly, Category="Input|Party")
	TArray<FKey> PortraitKeys = { EKeys::F1, EKeys::F2, EKeys::F3, EKeys::F4, EKeys::F5, EKeys::F6 };

	UPROPERTY(EditDefaultsOnly, Category="Input|Party")
	FKey ToggleLinksKey = EKeys::G;

	const UInputAction* FindAction(FGameplayTag Tag) const { return InputActions.FindRef(Tag).Get(); }

	UPROPERTY(EditDefaultsOnly, Category="Input")
	TObjectPtr<UInputMappingContext> InputMappingContext;

	UPROPERTY(EditDefaultsOnly, Category="Input", meta=(Categories="Input"))
	TMap<FGameplayTag, TObjectPtr<UInputAction>> InputActions;
};
