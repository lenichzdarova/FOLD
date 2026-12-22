#pragma once

#include "CoreMinimal.h"
#include "PlayerController/FOLDCursorComponent.h"
#include "PlayerController/CursorController.h"
#include "PlayerController/FOLDInputComponent.h"
#include "Engine/DataAsset.h"
#include "PlayerControllerConfig.generated.h"

UCLASS()
class FALLOUTOLD_API UPlayerControllerConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere)
	TSubclassOf<UFOLDInputComponent> InputHandlerClass;
	UPROPERTY(EditAnywhere)
	TObjectPtr<UInputConfig> InputConfig;

	UPROPERTY(EditAnywhere)
	TSubclassOf<UFOLDCursorComponent> CursorContextClass;

	UPROPERTY(EditAnywhere)
	TSubclassOf<UCursorController> CursorController;
	UPROPERTY(EditAnywhere)
	TSubclassOf<UWidgetCursor> CursorWidget;
	UPROPERTY(EditAnywhere)
	TMap<FGameplayTag, UTexture2D*> CursorIcons;
};
