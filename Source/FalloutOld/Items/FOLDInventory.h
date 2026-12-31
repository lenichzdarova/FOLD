#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Items/FOLDEquipment.h"
#include "FOLDInventory.generated.h"

struct FFOLDRuleActor;
class UFOLDAbilitySystemComponent;
class UFOLDCharacterInstance;
class UFOLDItemDefinition;
class UFOLDItemInstance;

// Exact source stack and observed balance. Never materialize pending UI selections.
struct FALLOUTOLD_API FFOLDStackAmount
{
	int32 Count = 0;
	int32 Observed = 0;

	bool Matches(int32 Available) const { return Available == Observed && Count > 0 && Count <= Available; }
};

using FFOLDStackSelection = TMap<FGuid, FFOLDStackAmount>;

struct FALLOUTOLD_API FFOLDLoad
{
	int64 Current = 0;
	int64 After = 0;
	int64 Limit = 0;
	bool bValid = false;
	bool Allowed() const { return bValid && (After <= Limit || After <= Current); }
	static FString Format(int64 Units);
	FString Summary() const;
};

DECLARE_MULTICAST_DELEGATE(FFOLDActiveHandChanged);
DECLARE_MULTICAST_DELEGATE(FFOLDEquipmentChanged);

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDInventory : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool Add(UFOLDItemInstance* Item);

	UFUNCTION(BlueprintPure, Category="Inventory")
	int64 Count(const UFOLDItemDefinition* ItemType) const;

	UFUNCTION(BlueprintPure, Category="Inventory")
	bool CanConsume(const UFOLDItemDefinition* ItemType, int64 Amount) const;

	bool Consume(UFOLDItemDefinition* ItemType, int64 Amount);
	UFOLDItemInstance* FindStack(FGuid ID) const;
	bool PayFor(UFOLDItemDefinition* ItemType, int64 Amount, TFunctionRef<bool()> Apply);
	bool UseOne(UFOLDItemInstance* Stack, TFunctionRef<bool()> Apply);

	UFUNCTION(BlueprintCallable, Category="Inventory")
	UFOLDItemInstance* Split(UFOLDItemInstance* Stack, int32 Amount);
	bool CanSplit(const UFOLDItemInstance* Stack) const;
	bool CanMerge(const UFOLDItemInstance* Into, const UFOLDItemInstance* From) const;
	bool Merge(UFOLDItemInstance* Into, UFOLDItemInstance* From);

	bool Whole(const TArray<UFOLDItemInstance*>& Batch, FFOLDStackSelection& Lines) const;
	FFOLDLoad Load(const UFOLDInventory* Other = nullptr, const FFOLDStackSelection& Out = {},
		const FFOLDStackSelection& In = {}) const;
	FFOLDLoad Adding(const UFOLDItemDefinition* Type, int32 Count, int32 Rounds = 0) const;
	bool CanTransfer(const UFOLDInventory* Other, const FFOLDStackSelection& Offer,
		const FFOLDStackSelection& Request) const;
	bool Transfer(UFOLDInventory* Other, const FFOLDStackSelection& Offer, const FFOLDStackSelection& Request);

	UFUNCTION(BlueprintPure, Category="Inventory")
	bool CanExchange(const UFOLDInventory* Other, const TArray<UFOLDItemInstance*>& Offer,
		const TArray<UFOLDItemInstance*>& Request) const;

	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool Exchange(UFOLDInventory* Other, const TArray<UFOLDItemInstance*>& Offer,
		const TArray<UFOLDItemInstance*>& Request);

	UFUNCTION(BlueprintCallable, Category="Equipment")
	bool Equip(UFOLDItemInstance* Item);

	UFUNCTION(BlueprintPure, Category="Equipment")
	bool CanEquip(const UFOLDItemInstance* Item) const;

	UFUNCTION(BlueprintCallable, Category="Equipment")
	bool Unequip(FGameplayTag Slot);

	UFUNCTION(BlueprintPure, Category="Equipment")
	UFOLDItemInstance* GetEquipped(FGameplayTag Slot) const { return Equipment.InSlot(Slot); }

	const FFOLDEquipment& Gear() const { return Equipment; }
	const TArray<TObjectPtr<UFOLDItemInstance>>& Items() const { return Stacks; }
	bool CanEquipIn(const UFOLDItemInstance* Item, FGameplayTag Slot) const;
	bool EquipIn(UFOLDItemInstance* Item, FGameplayTag Slot);
	bool SupportsEquipment() const;
	bool SupportsWeapons() const;
	bool CanSwitchHand() const { return !bUpdating && SupportsEquipment(); }
	bool SwitchHand();
	FFOLDEquipmentChanged& OnEquipmentChanged() { return EquipmentChanged; }
	FFOLDActiveHandChanged& OnActiveHandChanged() { return ActiveHandChanged; }
	int32 ReloadAmount() const;
	bool Reload();
	bool Fire(UFOLDItemInstance* Weapon, int32 Rounds);
	bool ThrowWeapon(UFOLDItemInstance* Weapon);
	bool CanUse(const UFOLDItemInstance* Item) const { return !bUpdating && CanRemove(Item); }

	void BindAbilities(UFOLDAbilitySystemComponent* Component);
	void ReadItems(FFOLDRuleActor& Out) const;
	bool ApplyItems(const FFOLDRuleActor& Before, const FFOLDRuleActor& After);

private:
	UPROPERTY(BlueprintReadOnly, Category="Inventory", meta=(AllowPrivateAccess="true"))
	TArray<TObjectPtr<UFOLDItemInstance>> Stacks;

	friend class UFOLDEntitySpawnSubsystem;
	friend class UPersistentDataSubsystem;
	friend class UFOLDLoadoutFragment;
	friend struct FFOLDCostPlan;

	bool FitsSlot(const UFOLDItemInstance* Item, FGameplayTag Slot) const;
	bool RestoreEquipment(UFOLDItemInstance* Item, FGameplayTag Slot);
	void Debit(UFOLDItemDefinition* ItemType, int64 Amount);
	bool CanAccept(const UFOLDItemInstance* Item) const;
	bool CanRemove(const UFOLDItemInstance* Item) const;
	bool IsAvailable(const UFOLDItemInstance& Item) const;
	void Attach(UFOLDItemInstance& Item, int32 Index = INDEX_NONE);
	int32 Detach(UFOLDItemInstance& Item);
	void GrantEquipment(UFOLDItemInstance& Item);

	UPROPERTY()
	FFOLDEquipment Equipment;

	TWeakObjectPtr<UFOLDAbilitySystemComponent> AbilitySystem;
	FFOLDActiveHandChanged ActiveHandChanged;
	FFOLDEquipmentChanged EquipmentChanged;
	bool bUpdating = false;
};
