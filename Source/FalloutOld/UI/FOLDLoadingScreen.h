#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FOLDLoadingScreen.generated.h"

class STextBlock;
class SVerticalBox;

// CommonLoadingScreen owns this widget across map changes, before a local HUD exists.
UCLASS()
class UFOLDLoadingScreen final : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	UWorld* GetLoadingWorld() const;
	FReply ReturnToStart();
	FReply Quit();

	TSharedPtr<STextBlock> Status;
	TSharedPtr<SVerticalBox> Recovery;
	TWeakObjectPtr<APlayerController> RecoveryPlayer;
};
