#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FOLDTargetBanner.generated.h"

class SBox;
class UFOLDInteractionPresenter;

UCLASS()
class UFOLDTargetBanner : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	void Refresh();
	TWeakObjectPtr<UFOLDInteractionPresenter> Presenter;
	TSharedPtr<SBox> Host;
};
