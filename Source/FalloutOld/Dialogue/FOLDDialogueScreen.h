#pragma once

#include "CoreMinimal.h"
#include "UI/FOLDMenuScreen.h"
#include "Dialogue/FOLDDialogueSession.h"
#include "FOLDDialogueScreen.generated.h"

class SBox;

UCLASS()
class FALLOUTOLD_API UFOLDDialogueScreen : public UFOLDMenuScreen
{
	GENERATED_BODY()

public:
	void Review();
	void Present(const FFOLDConversationView& View, UTexture2D* Texture);
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void NativeOnDeactivated() override;

private:
	void SelectReply(FFOLDChoiceToken Token);
	TSharedPtr<SBox> ContentBox;
	void Render();
	bool bReview = false;
	FFOLDConversationView Current;
	TArray<FString> Transcript;
	FString PendingReply;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Portrait;
};
