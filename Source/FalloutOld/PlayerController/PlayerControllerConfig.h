#pragma once

#include "CoreMinimal.h"
#include "PlayerController/FOLDCursorComponent.h"
#include "UI/WidgetCursor.h"
#include "PlayerController/FOLDInputComponent.h"
#include "Engine/DataAsset.h"
#include "PlayerControllerConfig.generated.h"

UCLASS()
class FALLOUTOLD_API UPlayerControllerConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Controls")
	TSubclassOf<UFOLDInputComponent> InputHandlerClass;
	UPROPERTY(EditDefaultsOnly, Category="Controls")
	TObjectPtr<UInputConfig> InputConfig;

	UPROPERTY(EditDefaultsOnly, Category="Controls")
	TSubclassOf<UFOLDCursorComponent> CursorContextClass;

	UPROPERTY(EditDefaultsOnly, Category="Controls")
	TSubclassOf<UWidgetCursor> CursorWidget;
	UPROPERTY(EditDefaultsOnly, Category="Controls")
	TMap<FGameplayTag, TObjectPtr<UTexture2D>> CursorIcons;

	UPROPERTY(EditDefaultsOnly, Category="Camera", meta=(ClampMin="1", Units="cm/s"))
	float CameraSpeed = 3000.f;

	bool IsUsable() const
	{
		return InputHandlerClass && !InputHandlerClass->HasAnyClassFlags(CLASS_Abstract)
			&& CursorContextClass && !CursorContextClass->HasAnyClassFlags(CLASS_Abstract)
			&& (!CursorWidget || !CursorWidget->HasAnyClassFlags(CLASS_Abstract))
			&& FMath::IsFinite(CameraSpeed) && CameraSpeed > 0.f
			&& InputConfig && InputConfig->InputMappingContext;
	}
};
