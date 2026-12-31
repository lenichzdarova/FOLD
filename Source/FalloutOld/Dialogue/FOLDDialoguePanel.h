#pragma once

#include "CoreMinimal.h"
#include "Dialogue/FOLDDialogueSession.h"

class SWidget;
class UTexture2D;

namespace FOLDDialoguePanel
{
	// Both the game and the authoring preview render this immutable snapshot.
	FALLOUTOLD_API TSharedRef<SWidget> Build(const FFOLDConversationView& View, UTexture2D* Portrait,
		TFunction<void(FFOLDChoiceToken)> Choose, TFunction<void()> Leave,
		TFunction<void()> Review = {}, const UObject* Owner = nullptr, TFunction<void()> Treat = {});
}
