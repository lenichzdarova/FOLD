#include "UI/FOLDHUDLayout.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Core/FOLDGameplayTags.h"

TOptional<FUIInputConfig> UFOLDHUDLayout::GetDesiredInputConfig() const
{
	// With NoCapture an uncaptured game viewport skips the initial mouse press.
	return FUIInputConfig(ECommonInputMode::All, EMouseCaptureMode::CaptureDuringMouseDown, false);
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
		PointSlot->SetPadding(FMargin(Tag == FOLDTags::HUDActions || Tag == FOLDTags::HUDParty ? 0.f : 16.f));
	};
	AddPoint(FOLDTags::HUDParty, HAlign_Left, VAlign_Center);
	AddPoint(FOLDTags::HUDStatus, HAlign_Left, VAlign_Top);
	AddPoint(FOLDTags::HUDActions, HAlign_Center, VAlign_Bottom);
	AddPoint(FOLDTags::HUDNotices, HAlign_Center, VAlign_Top);
}
