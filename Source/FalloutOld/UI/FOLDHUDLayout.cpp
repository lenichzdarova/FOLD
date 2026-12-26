#include "UI/FOLDHUDLayout.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Core/FOLDGameplayTags.h"

TOptional<FUIInputConfig> UFOLDHUDLayout::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::NoCapture, false);
}

void UFOLDHUDLayout::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (WidgetTree->RootWidget) return;

	auto* Root = WidgetTree->ConstructWidget<UOverlay>();
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Root;
	auto AddPoint = [this, Root](FGameplayTag Tag, EHorizontalAlignment Horizontal, EVerticalAlignment Vertical)
	{
		auto* Point = WidgetTree->ConstructWidget<UFOLDHUDPoint>();
		Point->SetPoint(Tag);
		auto* PointSlot = Root->AddChildToOverlay(Point);
		PointSlot->SetHorizontalAlignment(Horizontal);
		PointSlot->SetVerticalAlignment(Vertical);
		PointSlot->SetPadding(FMargin(16.f));
	};
	AddPoint(FOLDTags::HUDParty, HAlign_Left, VAlign_Center);
	AddPoint(FOLDTags::HUDStatus, HAlign_Left, VAlign_Bottom);
	AddPoint(FOLDTags::HUDActions, HAlign_Right, VAlign_Bottom);
	AddPoint(FOLDTags::HUDNotices, HAlign_Center, VAlign_Top);
}
