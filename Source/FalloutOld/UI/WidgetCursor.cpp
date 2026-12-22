#include "UI/WidgetCursor.h"

void UWidgetCursor::SetCursorAppearance(UTexture2D* CursorAppearance)
{
	if (cursorImage) cursorImage->SetBrushFromTexture(CursorAppearance);
}
