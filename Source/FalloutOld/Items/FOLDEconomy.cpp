#include "Items/FOLDEconomy.h"

#include "Character/FOLDCharacterFeatures.h"
#include "Character/FOLDCharacterInstance.h"
#include "Items/FOLDInventory.h"
#include "Items/FOLDItem.h"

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

bool FFOLDExchangeSelection::CommitTrade(UFOLDInventory& Buyer, UFOLDInventory& Seller) const
{
	if (Goods.IsEmpty()) return false;
	for (const auto* Inventory : {&Buyer, &Seller})
	{
		const auto* Owner = Inventory->GetTypedOuter<UFOLDCharacterInstance>();
		if (!Owner || !UFOLDCharacterFeaturesFragment::Supports(*Owner, UFOLDBarterComponent::StaticClass())) return false;
	}
	const int64 Asking = UFOLDEconomy::PriceOf(Seller, Goods);
	return Asking >= 0 && UFOLDEconomy::PriceOf(Buyer, Payment) >= Asking && Buyer.Transfer(&Seller, Payment, Goods);
}

bool FFOLDExchangeSelection::CollectLoot(UFOLDInventory& Recipient, UFOLDInventory& Source) const
{
	return Payment.IsEmpty() && !Goods.IsEmpty() && Recipient.Transfer(&Source, {}, Goods);
}
