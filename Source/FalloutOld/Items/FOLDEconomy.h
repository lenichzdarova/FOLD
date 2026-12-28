#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FOLDEconomy.generated.h"

class UFOLDInventory;
class UFOLDItemDefinition;
class UFOLDItemInstance;

USTRUCT(BlueprintType)
struct FFOLDLootEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Loot")
	TObjectPtr<UFOLDItemDefinition> Item;

	UPROPERTY(EditAnywhere, Category="Loot", meta=(ClampMin="1"))
	int32 Weight = 1;

	UPROPERTY(EditAnywhere, Category="Loot", meta=(ClampMin="1"))
	int32 Maximum = 1;
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDLootTable : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Loot")
	TArray<FFOLDLootEntry> Entries;

	UFUNCTION(BlueprintCallable, Category="Loot")
	UFOLDItemInstance* Roll(UFOLDInventory* Recipient, int32 Seed) const;
};

// A whole-stack offer records which side owns each item. Re-resolve when the player confirms.
struct FALLOUTOLD_API FFOLDExchangeSelection
{
	TSet<FGuid> Payment;
	TSet<FGuid> Goods;

	bool CommitTrade(UFOLDInventory& Buyer, UFOLDInventory& Seller) const;
	bool CollectLoot(UFOLDInventory& Recipient, UFOLDInventory& Source) const;
};

UCLASS()
class FALLOUTOLD_API UFOLDEconomy : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="Trade")
	static int64 Price(const TArray<UFOLDItemInstance*>& Items);

	UFUNCTION(BlueprintCallable, Category="Trade")
	static bool Trade(UFOLDInventory* Customer, UFOLDInventory* Vendor,
		const TArray<UFOLDItemInstance*>& Payment, const TArray<UFOLDItemInstance*>& Goods);
};
