#include "UI/FOLDInventoryTile.h"

#include "Blueprint/DragDropOperation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "InputCoreTypes.h"
#include "Items/FOLDItem.h"

void UFOLDInventoryTile::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	WidgetTree->RootWidget = WidgetTree->ConstructWidget<UTextBlock>();
}

void UFOLDInventoryTile::Configure(FText Caption, UFOLDItemInstance* Source, FGameplayTag Destination)
{
	Item = Source;
	TargetSlot = Destination;
	SetVisibility(ESlateVisibility::Visible);
	auto* Text = CastChecked<UTextBlock>(WidgetTree->RootWidget);
	Text->SetText(Caption);
	Text->SetColorAndOpacity(FSlateColor(Source ? FLinearColor(0.65f, 0.9f, 0.47f) : FLinearColor(0.96f, 0.68f, 0.28f)));
}

FReply UFOLDInventoryTile::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Item.IsValid() && Event.GetEffectingButton() == EKeys::LeftMouseButton)
		return FReply::Handled().DetectDrag(TakeWidget(), EKeys::LeftMouseButton);
	return Super::NativeOnMouseButtonDown(Geometry, Event);
}

void UFOLDInventoryTile::NativeOnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event,
	UDragDropOperation*& Operation)
{
	if (!Item.IsValid()) return;
	Operation = NewObject<UDragDropOperation>(this);
	Operation->Payload = Item.Get();
	auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(CastChecked<UTextBlock>(WidgetTree->RootWidget)->GetText());
	Operation->DefaultDragVisual = Text;
}

bool UFOLDInventoryTile::NativeOnDrop(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation)
{
	auto* Source = Operation ? Cast<UFOLDItemInstance>(Operation->Payload.Get()) : nullptr;
	return IsValid(Source) && Accept && Accept(Source, TargetSlot);
}
