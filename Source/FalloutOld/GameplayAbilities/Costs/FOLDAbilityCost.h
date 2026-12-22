#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "FOLDAbilityCost.generated.h"

class UAbilitySystemComponent;
class UFOLDCharacterInstance;
class UFOLDItemDefinition;

// Temporary per-check ledger. Never store mutable reservations on an ability CDO.
struct FALLOUTOLD_API FFOLDCostPlan
{
	int64 ActionPoints = 0;
	TMap<UFOLDItemDefinition*, int64> Items;

	static int32 AvailableActionPoints(const UAbilitySystemComponent& ASC);
	bool CanAfford(const UAbilitySystemComponent& ASC, FGameplayTagContainer* Failures) const;
	bool CanAffordItems(const UFOLDCharacterInstance* Character, FGameplayTagContainer* Failures) const;
	void Spend(UAbilitySystemComponent& ASC) const;
};

UCLASS(Abstract, EditInlineNew, DefaultToInstanced)
class FALLOUTOLD_API UFOLDAbilityCost : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Cost", meta=(ClampMin="1"))
	int32 Amount = 1;

	virtual bool Accumulate(FFOLDCostPlan& Plan) const { return false; }
};

UCLASS(meta=(DisplayName="Action points"))
class FALLOUTOLD_API UFOLDAbilityCostActionPoints : public UFOLDAbilityCost
{
	GENERATED_BODY()

public:
	virtual bool Accumulate(FFOLDCostPlan& Plan) const override;
};

UCLASS(meta=(DisplayName="Inventory item"))
class FALLOUTOLD_API UFOLDAbilityCostInventoryItem : public UFOLDAbilityCost
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Cost")
	TObjectPtr<UFOLDItemDefinition> Item;

	virtual bool Accumulate(FFOLDCostPlan& Plan) const override;
};

UCLASS(meta=(DisplayName="Ammunition from inventory"))
class FALLOUTOLD_API UFOLDAbilityCostAmmo : public UFOLDAbilityCostInventoryItem
{
	GENERATED_BODY()

public:
	virtual bool Accumulate(FFOLDCostPlan& Plan) const override;
};
