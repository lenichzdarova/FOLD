#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FOLDNoticeWidget.generated.h"

class UTextBlock;
class UFOLDInteractionPresenter;

// A passive HUD extension. Notices never change input or dismiss a menu.
UCLASS()
class FALLOUTOLD_API UFOLDNoticeWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void ShowNotice(const FText& Message);
	void HideNotice();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;

	TWeakObjectPtr<UFOLDInteractionPresenter> Presenter;
	FTimerHandle NoticeTimer;
};
