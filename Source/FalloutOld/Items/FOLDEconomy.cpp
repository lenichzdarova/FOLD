#include "Items/FOLDEconomy.h"

#include "Character/FOLDCharacterFeatures.h"
#include "Character/FOLDCharacterInstance.h"
#include "Items/FOLDInventory.h"
#include "Items/FOLDItem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacter.h"
#include "World/FOLDCommunity.h"
#include "World/FOLDWorldState.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Mechanics/Interaction/FOLDInteraction.h"

UFOLDItemInstance* UFOLDLootTable::Roll(UFOLDInventory* Recipient, int32 Seed) const
{
	auto* Registry = IsValid(Recipient) ? Recipient->GetTypedOuter<UFOLDEntitySubsystem>() : nullptr;
	if (!Registry || Entries.IsEmpty()) return nullptr;
	int32 Total = 0;
	for (const auto& Entry : Entries)
	{
		if (!IsValid(Entry.Item) || Entry.Weight <= 0 || Entry.Weight > MAX_int32 - Total
			|| Entry.Maximum < 1 || Entry.Maximum > Entry.Item->MaxStackSize) return nullptr;
		Total += Entry.Weight;
	}

	FRandomStream Stream(Seed);
	int32 Choice = Stream.RandRange(1, Total);
	for (const auto& Entry : Entries)
	{
		Choice -= Entry.Weight;
		if (Choice > 0) continue;
		auto* Stack = Registry->CreateItem(Entry.Item, Stream.RandRange(1, Entry.Maximum));
		if (Recipient->Add(Stack)) return Stack;
		if (Stack) Registry->ReleaseItem(Stack);
		return nullptr;
	}
	return nullptr;
}

namespace
{
	bool AddPrice(int64& Total, const UFOLDItemInstance& Item, int32 Amount)
	{
		const auto* Type = Cast<UFOLDItemDefinition>(Item.GetDefinition());
		if (!Type || Type->UnitPrice < 0 || Amount <= 0) return false;
		const int64 Line = int64(Type->UnitPrice) * Amount;
		if (Line > MAX_int64 - Total) return false;
		Total += Line;
		return true;
	}
}

int64 UFOLDEconomy::Price(const TArray<UFOLDItemInstance*>& Items)
{
	int64 Total = 0;
	TSet<FGuid> Seen;
	for (auto* Item : Items)
	{
		if (!IsValid(Item) || Seen.Contains(Item->GetInstanceID()) || !AddPrice(Total, *Item, Item->GetQuantity())) return -1;
		Seen.Add(Item->GetInstanceID());
	}
	return Total;
}

int64 UFOLDEconomy::PriceOf(const UFOLDInventory& Bag, const FFOLDStackSelection& Lines)
{
	int64 Total = 0;
	for (const auto& Pair : Lines)
	{
		const auto* Item = Bag.FindStack(Pair.Key);
		if (!Item || !Pair.Value.Matches(Item->GetQuantity()) || !AddPrice(Total, *Item, Pair.Value.Count)) return -1;
	}
	return Total;
}

bool UFOLDEconomy::Trade(UFOLDInventory* Customer, UFOLDInventory* Vendor,
	const TArray<UFOLDItemInstance*>& Payment, const TArray<UFOLDItemInstance*>& Goods)
{
	FFOLDExchangeSelection Selection;
	return IsValid(Customer) && IsValid(Vendor) && Customer->Whole(Payment, Selection.Payment)
		&& Vendor->Whole(Goods, Selection.Goods) && Selection.CommitTrade(*Customer, *Vendor);
}

void FFOLDTradeQuote::Rates(const UFOLDTradeSettings& Rules)
{
	// Round only the rate, never individual stacks.
	auto Steps = [&](int64 Value, int32 Width)
	{
		const int64 Step = FMath::Max(1,Width);
		const int64 Bias = Rules.bRoundSteps ? Step/2 : 0;
		return (Value + (Value < 0 ? -Bias : Bias)) / Step;
	};
	const int64 Adjustment = Steps(int64(Skill)-Rules.Reference,Rules.SkillStep) + Steps(Reputation,Rules.ReputationStep);
	const int32 Limit = FMath::Clamp(Rules.MaxSpread,0,99);
	BuyRate = 100 + int32(FMath::Clamp<int64>(int64(Rules.Markup)-Adjustment,0,Limit));
	SellRate = 100 - int32(FMath::Clamp<int64>(int64(Rules.Markdown)-Adjustment,0,Limit));
}

bool FFOLDTradeQuote::SameTerms(const FFOLDTradeQuote& Other) const
{
	auto SameLoad = [](const FFOLDLoad& A, const FFOLDLoad& B)
	{
		return A.Current==B.Current && A.After==B.After && A.Limit==B.Limit && A.bValid==B.bValid;
	};
	return bOpen == Other.bOpen && Negotiator == Other.Negotiator && Vendor == Other.Vendor
		&& Faction == Other.Faction && Skill == Other.Skill && Reputation == Other.Reputation
		&& BuyRate == Other.BuyRate && SellRate == Other.SellRate && Asking == Other.Asking && Credit == Other.Credit
		&& SameLoad(CustomerLoad,Other.CustomerLoad) && SameLoad(VendorLoad,Other.VendorLoad);
}

FFOLDTradeQuote FFOLDExchangeSelection::Quote(const UFOLDInventory& Buyer, const UFOLDInventory& Seller) const
{
	FFOLDTradeQuote Result;
	const auto* User = Buyer.GetTypedOuter<UFOLDCharacterInstance>();
	const auto* Trader = Seller.GetTypedOuter<UFOLDCharacterInstance>();
	if (!User || !Trader || Trader==User) return Result;
	for (const auto* Owner : {User, Trader})
		if (!UFOLDCharacterFeaturesFragment::Supports(*Owner, UFOLDBarterComponent::StaticClass())) return Result;
	Result.Negotiator = User->GetInstanceID();
	Result.Vendor = Trader->GetInstanceID();
	const auto* Rules = GetDefault<UFOLDTradeSettings>();
	Result.Skill = User->ReadStats().Skills.FindRef(Rules->Skill);
	auto* Customer = Cast<AFOLDCharacter>(User->GetRepresentation());
	auto* Merchant = Cast<AFOLDCharacter>(Trader->GetRepresentation());
	const auto* Type = Cast<UFOLDCharacterDefinition>(Trader->GetDefinition());
	if (Customer || Merchant)
	{
		if (!IsValid(Customer) || !IsValid(Merchant) || !Type || !Customer->GetWorld() || !Customer->GetGameInstance()
			|| Customer->GetWorld()!=Merchant->GetWorld()) return Result;
		auto* Market = Customer->GetWorld()->GetSubsystem<UFOLDCommunity>();
		auto* State = Customer->GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>();
		if (!Market || !State || !Market->CanTrade(*Customer,*Merchant)
			|| !FOLDInteraction::InReachFrom(Customer,Merchant,Customer->GetActorLocation(),FFOLDInteractionOption().Range)) return Result;
		Result.Faction = Type->Faction;
		Result.Reputation = State->Reputation(Result.Faction);
		Result.Rates(*Rules);
	}
	const int64 List = UFOLDEconomy::PriceOf(Seller, Goods);
	const int64 Offer = UFOLDEconomy::PriceOf(Buyer, Payment);
	if (List < 0 || Offer < 0 || List > MAX_int64/Result.BuyRate || Offer > MAX_int64/Result.SellRate) return Result;
	Result.Asking = List*Result.BuyRate;
	Result.Credit = Offer*Result.SellRate;
	Result.CustomerLoad = Buyer.Load(&Seller,Payment,Goods);
	Result.VendorLoad = Seller.Load(&Buyer,Goods,Payment);
	Result.bOpen = true;
	return Result;
}

bool FFOLDExchangeSelection::CommitTrade(UFOLDInventory& Buyer, UFOLDInventory& Seller, const FFOLDTradeQuote* Consent) const
{
	if (Goods.IsEmpty()) return false;
	const auto Current = Quote(Buyer,Seller);
	return (!Consent || Consent->SameTerms(Current)) && Current.CanPay() && Buyer.Transfer(&Seller,Payment,Goods);
}

bool FFOLDExchangeSelection::CollectLoot(UFOLDInventory& Recipient, UFOLDInventory& Source) const
{
	return Payment.IsEmpty() && !Goods.IsEmpty() && Recipient.Transfer(&Source, {}, Goods);
}
