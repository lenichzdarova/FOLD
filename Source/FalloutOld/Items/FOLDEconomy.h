#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DeveloperSettings.h"
#include "Items/FOLDInventory.h"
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

UCLASS(Config=Game, DefaultConfig)
class FALLOUTOLD_API UFOLDTradeSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, Category="Trade")
	FGameplayTag Skill;

	UPROPERTY(Config, EditAnywhere, Category="Trade")
	int32 Reference = 20;

	UPROPERTY(Config, EditAnywhere, Category="Trade", meta=(ClampMin="1"))
	int32 SkillStep = 5;

	UPROPERTY(Config, EditAnywhere, Category="Trade", meta=(ClampMin="1"))
	int32 ReputationStep = 5;

	UPROPERTY(Config, EditAnywhere, Category="Trade")
	int32 Markup = 10;

	UPROPERTY(Config, EditAnywhere, Category="Trade")
	int32 Markdown = 12;

	UPROPERTY(Config, EditAnywhere, Category="Trade")
	int32 MaxSpread = 50;

	// Round each signed rate adjustment to the nearest point, ties away from zero.
	// When disabled only full steps count. Prices themselves always remain exact.
	UPROPERTY(Config, EditAnywhere, Category="Trade")
	bool bRoundSteps = false;
};

struct FALLOUTOLD_API FFOLDTradeQuote
{
	FGuid Negotiator;
	FGuid Vendor;
	FGameplayTag Faction;
	int32 Skill = 0;
	int32 Reputation = 0;
	int32 BuyRate = 100;
	int32 SellRate = 100;
	int64 Asking = 0;
	int64 Credit = 0;
	FFOLDLoad CustomerLoad;
	FFOLDLoad VendorLoad;
	bool bOpen = false;

	void Rates(const UFOLDTradeSettings& Rules);
	bool SameTerms(const FFOLDTradeQuote& Other) const;
	bool CanPay() const { return bOpen && Asking >= 0 && Credit >= Asking && CustomerLoad.Allowed() && VendorLoad.Allowed(); }
};

// Re-resolve both quantities and owners when the player confirms.
struct FALLOUTOLD_API FFOLDExchangeSelection
{
	FFOLDStackSelection Payment;
	FFOLDStackSelection Goods;

	FFOLDTradeQuote Quote(const UFOLDInventory& Buyer, const UFOLDInventory& Seller) const;
	bool CommitTrade(UFOLDInventory& Buyer, UFOLDInventory& Seller, const FFOLDTradeQuote* Consent = nullptr) const;
	bool CollectLoot(UFOLDInventory& Recipient, UFOLDInventory& Source) const;
};

UCLASS()
class FALLOUTOLD_API UFOLDEconomy : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="Trade")
	static int64 Price(const TArray<UFOLDItemInstance*>& Items);
	static int64 PriceOf(const UFOLDInventory& Bag, const FFOLDStackSelection& Lines);

	UFUNCTION(BlueprintCallable, Category="Trade")
	static bool Trade(UFOLDInventory* Customer, UFOLDInventory* Vendor,
		const TArray<UFOLDItemInstance*>& Payment, const TArray<UFOLDItemInstance*>& Goods);
};
