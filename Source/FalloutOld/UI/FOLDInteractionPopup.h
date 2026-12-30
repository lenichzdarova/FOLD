#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UI/FOLDMenuScreen.h"
#include "FOLDInteractionPopup.generated.h"

class SBox;

UCLASS()
class FALLOUTOLD_API UFOLDInteractionPopup : public UFOLDMenuScreen
{
	GENERATED_BODY()

public:
	DECLARE_DELEGATE_OneParam(FOnChoice, int32);
	void Configure(TArray<FText> Labels, FOnChoice Callback, TArray<FGameplayTag> Actions = {},
		TOptional<FVector2D> ScreenPosition = {});
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;

private:
	friend class FFOLDPopupTest;
	static FMargin Placement(FVector2D Anchor, FVector2D Size, FVector2D View);
	TSharedRef<SWidget> BuildMenu();
	FReply Select(int32 Index);
	FReply Dismiss(const FGeometry& Geometry, const FPointerEvent& Event);

	TSharedPtr<SBox> ContentBox;
	TArray<FText> Rows;
	TArray<FGameplayTag> Commands;
	FOnChoice OnChoice;
	TOptional<FVector2D> MenuPosition;
};
