#include "UI/FOLDNoticeWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "TimerManager.h"

void UFOLDNoticeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	auto* Background = WidgetTree->ConstructWidget<UBorder>();
	Background->SetBrushColor(FLinearColor(0.012f, 0.023f, 0.019f, 0.94f));
	Background->SetPadding(FMargin(14.f, 8.f));
	Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.65f, 0.92f, 0.46f)));
	Background->SetContent(Label);
	WidgetTree->RootWidget = Background;
}

void UFOLDNoticeWidget::NativeConstruct()
{
	Super::NativeConstruct();
	HideNotice();
	if (auto* PC = GetOwningPlayer())
	{
		Presenter = PC->FindComponentByClass<UFOLDInteractionPresenter>();
		if (Presenter.IsValid()) Presenter->OnNotice.AddUObject(this, &ThisClass::ShowNotice);
	}
}

void UFOLDNoticeWidget::ShowNotice(const FText& Message)
{
	Label->SetText(Message);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	GetWorld()->GetTimerManager().SetTimer(NoticeTimer, this, &ThisClass::HideNotice, 2.5f, false);
}

void UFOLDNoticeWidget::HideNotice()
{
	SetVisibility(ESlateVisibility::Collapsed);
}

void UFOLDNoticeWidget::NativeDestruct()
{
	if (Presenter.IsValid()) Presenter->OnNotice.RemoveAll(this);
	Presenter.Reset();
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(NoticeTimer);
	Super::NativeDestruct();
}
