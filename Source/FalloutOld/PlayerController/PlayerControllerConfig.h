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

	bool IsUsable() const
	{
		return InputHandlerClass && !InputHandlerClass->HasAnyClassFlags(CLASS_Abstract)
			&& CursorContextClass && !CursorContextClass->HasAnyClassFlags(CLASS_Abstract)
			&& (!CursorController || !CursorController->HasAnyClassFlags(CLASS_Abstract))
			&& (!CursorWidget || !CursorWidget->HasAnyClassFlags(CLASS_Abstract))
			&& InputConfig && InputConfig->InputMappingContext;
	}
};
