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

int64 UFOLDEconomy::Price(const TArray<UFOLDItemInstance*>& Items)
{
	int64 Total = 0;
	TSet<UFOLDItemInstance*> Seen;
	for (auto* Item : Items)
	{
		if (!IsValid(Item) || Seen.Contains(Item) || Item->GetQuantity() <= 0) return -1;
		Seen.Add(Item);
		const auto* Definition = Cast<UFOLDItemDefinition>(Item->GetDefinition());
		if (!Definition || Definition->UnitPrice < 0) return -1;
		const int64 Price = int64(Definition->UnitPrice) * Item->GetQuantity();
		if (Price > MAX_int64 - Total) return -1;
		Total += Price;
	}
	return Total;
}

bool UFOLDEconomy::Trade(UFOLDInventory* Customer, UFOLDInventory* Vendor,
	const TArray<UFOLDItemInstance*>& Payment, const TArray<UFOLDItemInstance*>& Goods)
{
	if (!IsValid(Customer) || !IsValid(Vendor) || Goods.IsEmpty()) return false;
	for (const auto* Inventory : { Customer, Vendor })
	{
		const auto* Owner = Inventory->GetTypedOuter<UFOLDCharacterInstance>();
		if (!Owner || !UFOLDCharacterFeaturesFragment::Supports(*Owner, UFOLDBarterComponent::StaticClass()))
			return false;
	}
	const int64 Asking = Price(Goods);
	return Asking >= 0 && Price(Payment) >= Asking && Customer->Exchange(Vendor, Payment, Goods);
}

namespace
{
	bool ResolveStacks(const UFOLDInventory& Inventory, const TSet<FGuid>& Selection,
		TArray<UFOLDItemInstance*>& Out)
	{
		for (const auto& Item : Inventory.Items())
		{
			if (IsValid(Item.Get()) && Selection.Contains(Item->GetInstanceID())) Out.Add(Item);
		}
		return Out.Num() == Selection.Num();
	}
}

bool FFOLDExchangeSelection::CommitTrade(UFOLDInventory& Buyer, UFOLDInventory& Seller) const
{
	TArray<UFOLDItemInstance*> Offer, Requested;
	return !Goods.IsEmpty() && ResolveStacks(Buyer, Payment, Offer) && ResolveStacks(Seller, Goods, Requested)
		&& UFOLDEconomy::Trade(&Buyer, &Seller, Offer, Requested);
}

bool FFOLDExchangeSelection::CollectLoot(UFOLDInventory& Recipient, UFOLDInventory& Source) const
{
	TArray<UFOLDItemInstance*> Requested;
	return Payment.IsEmpty() && !Goods.IsEmpty() && ResolveStacks(Source, Goods, Requested)
		&& Recipient.Exchange(&Source, {}, Requested);
}
