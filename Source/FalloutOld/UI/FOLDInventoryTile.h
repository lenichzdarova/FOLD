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

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event,
		UDragDropOperation*& Operation) override;
	virtual bool NativeOnDrop(const FGeometry& Geometry, const FDragDropEvent& Event, UDragDropOperation* Operation) override;

private:
	TWeakObjectPtr<UFOLDItemInstance> Item;
	FGameplayTag TargetSlot;
};
