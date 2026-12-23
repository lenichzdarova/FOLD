#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "GameplayTagContainer.h"
#include "FOLDInventory.generated.h"

struct FFOLDRuleActor;
class UFOLDCharacterInstance;
class UFOLDItemDefinition;
class UFOLDItemInstance;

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

	UFUNCTION(BlueprintCallable, Category="Inventory")
	UFOLDItemInstance* Split(UFOLDItemInstance* Stack, int32 Amount);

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
	UFOLDItemInstance* GetEquipped(FGameplayTag Slot) const { return Equipment.FindRef(Slot).Get(); }

	void BindAbilities(UAbilitySystemComponent* Component);
	void ReadItems(FFOLDRuleActor& Out) const;
	bool ApplyItems(const FFOLDRuleActor& Before, const FFOLDRuleActor& After);

private:
	UPROPERTY(BlueprintReadOnly, Category="Inventory", meta=(AllowPrivateAccess="true"))
	TArray<TObjectPtr<UFOLDItemInstance>> Stacks;

	friend class UFOLDEntitySpawnSubsystem;
	friend class UPersistentDataSubsystem;
	friend struct FFOLDCostPlan;

	bool FitsSlot(const UFOLDItemInstance* Item) const;
	bool RestoreEquipment(UFOLDItemInstance* Item);
	void Debit(UFOLDItemDefinition* ItemType, int64 Amount);
	bool CanAccept(const UFOLDItemInstance* Item) const;
	bool CanRemove(const UFOLDItemInstance* Item) const;
	bool IsAvailable(const UFOLDItemInstance& Item) const;
	void Attach(UFOLDItemInstance& Item, int32 Index = INDEX_NONE);
	int32 Detach(UFOLDItemInstance& Item);
	void RefreshGrants();

	UPROPERTY()
	TMap<FGameplayTag, TObjectPtr<UFOLDItemInstance>> Equipment;

	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
	FFOLDGrantedAbilities Grants;
	bool bUpdating = false;
};
