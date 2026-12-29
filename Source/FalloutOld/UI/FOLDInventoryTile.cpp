#include "UI/FOLDInventoryTile.h"

#include "Blueprint/DragDropOperation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "InputCoreTypes.h"
#include "Items/FOLDItem.h"
#include "UI/FOLDRetroCanvas.h"
#include "Widgets/SOverlay.h"

void UFOLDInventoryTile::Configure(FText Caption, UFOLDItemInstance* Source, FGameplayTag Destination)
{
	Item = Source;
	TargetSlot = Destination;
	Description = Caption;
	SetToolTipText(Caption);
	SetIsFocusable(Source!=nullptr);
	SetVisibility(ESlateVisibility::Visible);
}

TSharedRef<SWidget> UFOLDInventoryTile::RebuildWidget()
{
	Super::RebuildWidget();
	using namespace FOLDRetro;
	if (!Item.IsValid()) return Line(Description.ToString(),9,Gold);
	auto* Theme = UFOLDRetroTheme::Get();
	const auto Key = Theme ? Theme->Art(Item->GetDefinition()) : FName(TEXT("Unknown"));
	const auto Count = Item->GetQuantity();
	return SNew(SOverlay)
		+ SOverlay::Slot().Padding(5,4)[Image(Key)]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(3,0)
			[Line(Count>1 ? FString::Printf(TEXT("×%d"),Count) : FString(),10,Ivory,true)];
}

FReply UFOLDInventoryTile::NativeOnMouseButtonUp(const FGeometry& Geometry,const FPointerEvent& Event)
{
	if (Event.GetEffectingButton()==EKeys::LeftMouseButton && bPressed)
	{
		bPressed = false;
		if (Item.IsValid() && Inspect) Inspect();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonUp(Geometry,Event);
}

FReply UFOLDInventoryTile::NativeOnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
	if (Event.GetKey()==EKeys::Enter && Item.IsValid() && Inspect)
	{
		Inspect();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry,Event);
}

FReply UFOLDInventoryTile::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Item.IsValid() && Event.GetEffectingButton() == EKeys::RightMouseButton && Inspect)
	{
		Inspect();
		return FReply::Handled();
	}
	if (Item.IsValid() && Event.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bPressed = true;
		return FReply::Handled().DetectDrag(TakeWidget(), EKeys::LeftMouseButton);
	}
	return Super::NativeOnMouseButtonDown(Geometry, Event);
}

void UFOLDInventoryTile::NativeOnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event,
	UDragDropOperation*& Operation)
{
	bPressed = false;
	if (!Item.IsValid()) return;
	Operation = NewObject<UDragDropOperation>(this);
	Operation->Payload = Item.Get();
	auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(Description);
	Operation->DefaultDragVisual = Text;
}

bool UFOLDInventoryTile::NativeOnDrop(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation)
{
	auto* Source = Operation ? Cast<UFOLDItemInstance>(Operation->Payload.Get()) : nullptr;
	return IsValid(Source) && Accept && Accept(Source, TargetSlot);
}
