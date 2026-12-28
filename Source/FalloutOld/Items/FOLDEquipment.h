#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "FOLDEquipment.generated.h"

class UFOLDItemInstance;

// References only. The inventory remains the sole owner of each physical item.
USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDEquipment
{
	GENERATED_BODY()

	FGameplayTag ActiveHand() const;
	FGameplayTag OtherHand() const;
	FGameplayTag SlotOf(const UFOLDItemInstance* Item) const;
	UFOLDItemInstance* InSlot(FGameplayTag Slot) const { return Slots.FindRef(Slot).Get(); }
	UFOLDItemInstance* Weapon() const { return InSlot(ActiveHand()); }
	FGameplayTag ResolveSlot(const UFOLDItemInstance& Item, FGameplayTag Preferred) const;

private:
	friend class UFOLDInventory;
	friend class UPersistentDataSubsystem;

	UPROPERTY()
	TMap<FGameplayTag, TObjectPtr<UFOLDItemInstance>> Slots;

	bool bOffHand = false;
};
