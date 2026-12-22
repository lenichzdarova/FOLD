#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FOLDInteractionPopup.generated.h"

// A small native popup for the prototype. The cursor component owns the actual choices.
UCLASS()
class FALLOUTOLD_API UFOLDInteractionPopup : public UUserWidget
{
	GENERATED_BODY()

public:
	DECLARE_DELEGATE_OneParam(FOnChoice, int32);
	FOnChoice OnChoice;
	TArray<FText> Rows;
	bool bNotice = false;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
