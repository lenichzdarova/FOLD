#pragma once

#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "FOLDInventoryTile.generated.h"

class UFOLDItemInstance;

UCLASS()
class FALLOUTOLD_API UFOLDInventoryTile : public UUserWidget
{
	GENERATED_BODY()

public:
	void Configure(FText Caption, UFOLDItemInstance* Source, FGameplayTag Destination = FGameplayTag());
	TFunction<bool(UFOLDItemInstance*, FGameplayTag)> Accept;

	TFunction<void()> Inspect;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event,
		UDragDropOperation*& Operation) override;
	virtual bool NativeOnDrop(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation) override;

private:
	TWeakObjectPtr<UFOLDItemInstance> Item;
	FGameplayTag TargetSlot;
	FText Description;
	bool bPressed = false;
};
