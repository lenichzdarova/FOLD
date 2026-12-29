#include "UI/FOLDPrimaryGameLayout.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Core/FOLDGameplayTags.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

namespace
{
	// Back to front. Only the bottom layer passes input to the world.
	const TArray<FGameplayTag>& LayerOrder()
	{
		static const TArray<FGameplayTag> Tags{
			FOLDTags::LayerGame, FOLDTags::LayerGameMenu, FOLDTags::LayerDialogue,
			FOLDTags::LayerMenu, FOLDTags::LayerModal
		};
		return Tags;
	}
}

void UFOLDPrimaryGameLayout::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	auto* Root = WidgetTree->ConstructWidget<UOverlay>();
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Root;
	for (const FGameplayTag Tag : LayerOrder())
	{
		// CommonUI controls stack visibility. Keep pointer routing on a separate parent.
		auto* Surface = WidgetTree->ConstructWidget<UOverlay>();
		auto* LayerSlot = Root->AddChildToOverlay(Surface);
		LayerSlot->SetHorizontalAlignment(HAlign_Fill);
		LayerSlot->SetVerticalAlignment(VAlign_Fill);
		auto* Stack = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>();
		// Interaction chains can open the next screen in the same input event.
		// CommonUI otherwise keeps the outgoing widget active until the transition ends.
		if (Tag != FOLDTags::LayerGame)
			Stack->SetTransitionDuration(0.f);
		auto* StackSlot = Surface->AddChildToOverlay(Stack);
		StackSlot->SetHorizontalAlignment(HAlign_Fill);
		StackSlot->SetVerticalAlignment(VAlign_Fill);
		RegisterLayer(Tag, Stack);
		Stack->OnDisplayedWidgetChanged().AddUObject(this, &ThisClass::RefreshHitTesting);
	}
	RefreshHitTesting(nullptr);
}

void UFOLDPrimaryGameLayout::RefreshHitTesting(UCommonActivatableWidget* DisplayedWidget)
{
	// A small modal must also shield buttons outside its bounds on lower layers.
	bool bCovered = false;
	const auto& Order = LayerOrder();
	for (int32 Index = Order.Num() - 1; Index >= 0; --Index)
	{
		auto* Layer = GetLayerWidget(Order[Index]);
		if (!Layer || !Layer->GetParent()) continue;
		const bool bInteractive = !bCovered && Layer->GetActiveWidget();
		Layer->GetParent()->SetVisibility(bInteractive
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible);
		bCovered = bCovered || bInteractive;
	}
}

bool UFOLDPrimaryGameLayout::BlocksGameplay(APlayerController* Controller)
{
	auto* Layout = GetPrimaryGameLayout(Controller);
	if (!Layout) return false;

	for (const FGameplayTag Tag : LayerOrder())
	{
		if (Tag == FOLDTags::LayerGame) continue;
		auto* Layer = Layout->GetLayerWidget(Tag);
		if (Layer && Layer->GetActiveWidget()) return true;
	}
	return false;
}

void UFOLDPrimaryGameLayout::ClearWorldLayers()
{
	const auto& Tags = LayerOrder();
	for (int32 Index = Tags.Num() - 1; Index >= 0; --Index)
	{
		if (auto* Layer = GetLayerWidget(Tags[Index])) Layer->ClearWidgets();
	}
}
