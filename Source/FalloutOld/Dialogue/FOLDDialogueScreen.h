#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "Dialogue/FOLDDialogueSession.h"
#include "FOLDDialogueScreen.generated.h"

class SBox;

UCLASS()
class FALLOUTOLD_API UFOLDDialogueScreen : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	void Present(const FFOLDConversationView& View, UTexture2D* Texture);
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void NativeOnDeactivated() override;

private:
	void SelectReply(FFOLDChoiceToken Token);
	TSharedPtr<SBox> ContentBox;
	TArray<FFOLDResponse> Choices;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Portrait;
};
