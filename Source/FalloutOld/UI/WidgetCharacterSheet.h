#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "GameplayActors/FOLDCharacter.h"
#include "WidgetCharacterSheet.generated.h"

UCLASS(Blueprintable,BlueprintType, Abstract)
class FALLOUTOLD_API UWidgetCharacterSheet : public UUserWidget
{
	GENERATED_BODY()

protected:
	UPROPERTY(meta=(BindWidget),BlueprintReadOnly)
	UButton* CancelButton;
};
