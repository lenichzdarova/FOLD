#include "Items/FOLDInventory.h"

#include "AbilitySystemComponent.h"
#include "Character/FOLDCharacterInstance.h"
#include "Items/FOLDItem.h"

bool UFOLDInventory::CanAccept(const UFOLDItemInstance* Item) const
{
	const auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	return Registry && Registry->Owns(GetTypedOuter<UFOLDCharacterInstance>()) && Registry->Owns(Item)
		&& !Item->Holder.IsValid() && Item->Quantity > 0 && !Item->bTransferring;
}

bool UFOLDInventory::CanRemove(const UFOLDItemInstance* Item) const
{
	const auto* Owner = GetTypedOuter<UFOLDCharacterInstance>();
	return Owner && IsValid(Item) && Item->Holder == Owner->GetInstanceID()
		&& Stacks.Contains(Item) && IsAvailable(*Item);
}

bool UFOLDInventory::IsAvailable(const UFOLDItemInstance& Item) const
{
	const auto* Type = Cast<UFOLDItemDefinition>(Item.GetDefinition());
	return !Item.bTransferring && Type && GetEquipped(Type->Slot) != &Item;
}

void UFOLDInventory::Attach(UFOLDItemInstance& Item, int32 Index)
{
	Item.Holder = GetTypedOuter<UFOLDCharacterInstance>()->GetInstanceID();
	if (Index == INDEX_NONE) Stacks.Add(&Item);
	else Stacks.Insert(&Item, FMath::Min(Index, Stacks.Num()));
}

bool UFOLDInventory::Add(UFOLDItemInstance* Item)
{
	if (!CanAccept(Item) || !Item->GroundMap.IsNone() || Item->GetRepresentation()) return false;
	Attach(*Item);
	return true;
}

int32 UFOLDInventory::Detach(UFOLDItemInstance& Item)
{
	const int32 Index = Stacks.IndexOfByKey(&Item);
	check(Index != INDEX_NONE);
	Stacks.RemoveAt(Index);
	Item.Holder.Invalidate();
	return Index;
}

int64 UFOLDInventory::Count(const UFOLDItemDefinition* ItemType) const
{
	int64 Total = 0;
	for (const auto& Stack : Stacks)
	{
		if (Stack->GetDefinition() == ItemType && IsAvailable(*Stack)) Total += Stack->GetQuantity();
	}
	return Total;
}

bool UFOLDInventory::Consume(UFOLDItemDefinition* ItemType, int64 Amount)
{
	auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	if (!Registry || !Registry->Owns(GetTypedOuter<UFOLDCharacterInstance>()) || !IsValid(ItemType)
		|| Amount <= 0 || Count(ItemType) < Amount) return false;

	for (int32 Index = Stacks.Num() - 1; Index >= 0 && Amount > 0; --Index)
	{
		auto* Stack = Stacks[Index].Get();
		if (Stack->GetDefinition() != ItemType || !IsAvailable(*Stack)) continue;
		const int32 Used = static_cast<int32>(FMath::Min<int64>(Stack->Quantity, Amount));
		Amount -= Used;
		if (Used == Stack->Quantity)
		{
			Stacks.RemoveAt(Index);
			Stack->Holder.Invalidate();
			verify(Registry->ReleaseItem(Stack));
		}
		else Stack->Quantity -= Used;
	}
	return true;
}

UFOLDItemInstance* UFOLDInventory::Split(UFOLDItemInstance* Stack, int32 Amount)
{
	if (!CanRemove(Stack) || Amount < 1 || Amount >= Stack->Quantity) return nullptr;
	auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	if (!Registry || !Registry->Owns(Stack)) return nullptr;
	auto* Part = Registry->CreateItem(Cast<UFOLDItemDefinition>(Stack->GetDefinition()), Amount);
	if (!Part) return nullptr;
	Stack->Quantity -= Amount;
	Attach(*Part);
	return Part;
}

bool UFOLDInventory::Exchange(UFOLDInventory* Other, const TArray<UFOLDItemInstance*>& Offer,
	const TArray<UFOLDItemInstance*>& Request)
{
	const auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	if (!Registry || !IsValid(Other) || this == Other || (Offer.IsEmpty() && Request.IsEmpty())
		|| !Registry->Owns(GetTypedOuter<UFOLDCharacterInstance>())
		|| !Registry->Owns(Other->GetTypedOuter<UFOLDCharacterInstance>())) return false;

	TSet<UFOLDItemInstance*> Seen;
	auto Validate = [&](const UFOLDInventory& Source, const TArray<UFOLDItemInstance*>& List)
	{
		for (auto* Item : List)
		{
			if (!Registry->Owns(Item) || !Source.CanRemove(Item) || Seen.Contains(Item)) return false;
			Seen.Add(Item);
		}
		return true;
	};
	if (!Validate(*this, Offer) || !Validate(*Other, Request)) return false;

	// No callbacks or fallible operations between the two transfers.
	for (auto* Item : Offer)
	{
		Detach(*Item);
		Other->Attach(*Item);
	}
	for (auto* Item : Request)
	{
		Other->Detach(*Item);
		Attach(*Item);
	}
	return true;
}

bool UFOLDInventory::Equip(UFOLDItemInstance* Item)
{
	if (bUpdating || !CanRemove(Item) || Item->Quantity != 1) return false;
	const auto* Definition = CastChecked<UFOLDItemDefinition>(Item->GetDefinition());
	if (!Definition->Slot.IsValid() || Equipment.Contains(Definition->Slot)) return false;
	Equipment.Add(Definition->Slot, Item);
	RefreshGrants();
	return true;
}

bool UFOLDInventory::Unequip(FGameplayTag Slot)
{
	if (bUpdating || !Equipment.Remove(Slot)) return false;
	RefreshGrants();
	return true;
}

void UFOLDInventory::BindAbilities(UAbilitySystemComponent* Component)
{
	if (AbilitySystem.Get() == Component) return;
	if (auto* Previous = AbilitySystem.Get()) Grants.Revoke(*Previous);
	AbilitySystem = Component;
	RefreshGrants();
}

void UFOLDInventory::RefreshGrants()
{
	auto* ASC = AbilitySystem.Get();
	if (!ASC || bUpdating) return;
	TGuardValue<bool> Guard(bUpdating, true);
	// Reconcile the entire equipment source so overlapping grants survive removal of one item.
	Grants.Revoke(*ASC);
	for (const auto& Pair : Equipment)
	{
		const auto* Definition = CastChecked<UFOLDItemDefinition>(Pair.Value->GetDefinition());
		if (Definition->Abilities && AbilitySystem.IsValid()) Definition->Abilities->Grant(*ASC, Grants);
	}
}
