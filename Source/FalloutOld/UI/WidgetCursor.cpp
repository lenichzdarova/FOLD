#include "UI/WidgetCursor.h"

#include "Components/Image.h"

void UWidgetCursor::SetCursorAppearance(UTexture2D* CursorAppearance)
{
	if (cursorImage) cursorImage->SetBrushFromTexture(CursorAppearance);
}
