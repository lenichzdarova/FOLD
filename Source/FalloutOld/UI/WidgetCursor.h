#pragma once

#include "Blueprint/UserWidget.h"
#include "WidgetCursor.generated.h"

class UImage;

UCLASS(Abstract)
class FALLOUTOLD_API UWidgetCursor : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetCursorAppearance(UTexture2D* CursorAppearance);

protected:
	// Serialized name of the image in WBP_Cursor.
	UPROPERTY(meta=(BindWidget), BlueprintReadOnly)
	TObjectPtr<UImage> cursorImage;
};
