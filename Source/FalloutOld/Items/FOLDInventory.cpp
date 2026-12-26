#include "Items/FOLDInventory.h"

#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "Character/FOLDCharacterInstance.h"
#include "Items/FOLDItem.h"
#include "Rules/FOLDRuleScope.h"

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

bool UFOLDInventory::CanConsume(const UFOLDItemDefinition* ItemType, int64 Amount) const
{
	const auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	const auto* Owner = GetTypedOuter<UFOLDCharacterInstance>();
	if (bUpdating || !Registry || !Registry->Owns(Owner) || !IsValid(ItemType)
		|| Amount <= 0 || Count(ItemType) < Amount) return false;

	FFOLDRuleScope Scope(Owner);
	return ItemType->Allows(EFOLDItemOperation::Consume, Scope);
}

bool UFOLDInventory::Consume(UFOLDItemDefinition* ItemType, int64 Amount)
{
	if (!CanConsume(ItemType, Amount)) return false;
	Debit(ItemType, Amount);
	return true;
}

// The caller has validated the full batch. No queries or callbacks between debits.
void UFOLDInventory::Debit(UFOLDItemDefinition* ItemType, int64 Amount)
{
	auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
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
	check(Amount == 0);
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

bool UFOLDInventory::CanExchange(const UFOLDInventory* Other, const TArray<UFOLDItemInstance*>& Offer,
	const TArray<UFOLDItemInstance*>& Request) const
{
	const auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	if (!Registry || !IsValid(Other) || bUpdating || Other->bUpdating || this == Other || (Offer.IsEmpty() && Request.IsEmpty())
		|| !Registry->Owns(GetTypedOuter<UFOLDCharacterInstance>())
		|| !Registry->Owns(Other->GetTypedOuter<UFOLDCharacterInstance>())) return false;

	TSet<UFOLDItemInstance*> Seen;
	auto Validate = [&](const UFOLDInventory& Source, const UFOLDInventory& Recipient,
		const TArray<UFOLDItemInstance*>& List)
	{
		FFOLDRuleScope Scope(Source.GetTypedOuter<UFOLDCharacterInstance>(), Recipient.GetTypedOuter<UFOLDCharacterInstance>());
		for (auto* Item : List)
		{
			if (!Registry->Owns(Item) || !Source.CanRemove(Item) || Seen.Contains(Item)) return false;
			const auto* Type = CastChecked<UFOLDItemDefinition>(Item->GetDefinition());
			if (!Type->Allows(EFOLDItemOperation::Exchange, Scope)) return false;
			Seen.Add(Item);
		}
		return true;
	};
	return Validate(*this, *Other, Offer) && Validate(*Other, *this, Request);
}

bool UFOLDInventory::Exchange(UFOLDInventory* Other, const TArray<UFOLDItemInstance*>& Offer,
	const TArray<UFOLDItemInstance*>& Request)
{
	if (!CanExchange(Other, Offer, Request)) return false;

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

bool UFOLDInventory::FitsSlot(const UFOLDItemInstance* Item) const
{
	if (bUpdating || !CanRemove(Item) || Item->Quantity != 1) return false;
	const auto* Definition = CastChecked<UFOLDItemDefinition>(Item->GetDefinition());
	return Definition->Slot.IsValid() && !Equipment.Contains(Definition->Slot);
}

bool UFOLDInventory::CanEquip(const UFOLDItemInstance* Item) const
{
	if (!FitsSlot(Item)) return false;
	FFOLDRuleScope Scope(GetTypedOuter<UFOLDCharacterInstance>());
	return CastChecked<UFOLDItemDefinition>(Item->GetDefinition())->Allows(EFOLDItemOperation::Equip, Scope);
}

bool UFOLDInventory::Equip(UFOLDItemInstance* Item)
{
	if (!CanEquip(Item)) return false;
	Equipment.Add(CastChecked<UFOLDItemDefinition>(Item->GetDefinition())->Slot, Item);
	TGuardValue<bool> Guard(bUpdating, true);
	GrantEquipment(*Item);
	return true;
}

bool UFOLDInventory::RestoreEquipment(UFOLDItemInstance* Item)
{
	// Loading staged objects must not inspect the outgoing campaign or activate GAS.
	if (AbilitySystem.IsValid() || !FitsSlot(Item)) return false;
	Equipment.Add(CastChecked<UFOLDItemDefinition>(Item->GetDefinition())->Slot, Item);
	return true;
}

bool UFOLDInventory::Unequip(FGameplayTag Slot)
{
	TObjectPtr<UFOLDItemInstance> Removed;
	if (bUpdating || !Equipment.RemoveAndCopyValue(Slot, Removed)) return false;

	TGuardValue<bool> Guard(bUpdating, true);
	if (auto* ASC = AbilitySystem.Get()) ASC->RevokeAbilities(Removed->GetInstanceID());
	return true;
}

void UFOLDInventory::BindAbilities(UFOLDAbilitySystemComponent* Component)
{
	if (AbilitySystem.Get() == Component) return;
	TGuardValue<bool> Guard(bUpdating, true);
	const auto Previous = AbilitySystem;
	AbilitySystem = Component;
	for (const auto& Pair : Equipment)
	{
		if (Previous.IsValid()) Previous->RevokeAbilities(Pair.Value->GetInstanceID());
	}

	if (!Component) return;
	// Restore in a stable order even if the serialized map's iteration order changed.
	TArray<FGameplayTag> Slots;
	Equipment.GetKeys(Slots);
	Slots.Sort([](const FGameplayTag& A, const FGameplayTag& B)
	{
		return A.GetTagName().LexicalLess(B.GetTagName());
	});
	for (const auto& Slot : Slots)
	{
		if (!AbilitySystem.IsValid() || AbilitySystem.Get() != Component) break;
		GrantEquipment(*Equipment.FindChecked(Slot));
	}
}

void UFOLDInventory::GrantEquipment(UFOLDItemInstance& Item)
{
	const auto* Definition = CastChecked<UFOLDItemDefinition>(Item.GetDefinition());
	if (Definition->Abilities && AbilitySystem.IsValid())
	{
		AbilitySystem->GrantAbilities(Item.GetInstanceID(), Item, Definition->Abilities->Abilities);
	}
}

void UFOLDInventory::ReadItems(FFOLDRuleActor& Out) const
{
	Out.Items.Reset();
	Out.Equipped.Reset();
	for (const auto& Item : Stacks)
	{
		auto* Type = CastChecked<UFOLDItemDefinition>(Item->GetDefinition());
		if (IsAvailable(*Item)) Out.Items.FindOrAdd(Type) += Item->GetQuantity();
		else if (GetEquipped(Type->Slot) == Item.Get()) Out.Equipped.Add(Type);
	}
}

bool UFOLDInventory::ApplyItems(const FFOLDRuleActor& Before, const FFOLDRuleActor& After)
{
	auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	if (!Registry || !Registry->Owns(GetTypedOuter<UFOLDCharacterInstance>()) || bUpdating) return false;

	// Allocate rewards before removing anything. Bound the total number of new objects per choice.
	int64 NewStacks = 0;
	for (const auto& Pair : Before.Items)
	{
		if (!IsValid(Pair.Key) || Count(Pair.Key) != Pair.Value) return false;
	}
	for (const auto& Pair : After.Items)
	{
		if (!IsValid(Pair.Key) || Pair.Value < 0 || Pair.Key->MaxStackSize < 1) return false;
		const int64 Extra = Pair.Value - Before.Items.FindRef(Pair.Key);
		if (Extra <= 0) continue;
		const int64 Required = 1 + (Extra - 1) / Pair.Key->MaxStackSize;
		if (Required > 256 - NewStacks) return false;
		NewStacks += Required;
	}
	TArray<UFOLDItemInstance*> Prepared;
	for (const auto& Pair : After.Items)
	{
		int64 Extra = Pair.Value - Before.Items.FindRef(Pair.Key);
		while (Extra > 0)
		{
			const int32 Amount = static_cast<int32>(FMath::Min<int64>(Extra, Pair.Key->MaxStackSize));
			auto* Item = Registry->CreateItem(Pair.Key, Amount);
			if (!Item)
			{
				for (auto* Reserved : Prepared) Registry->ReleaseItem(Reserved);
				return false;
			}
			Prepared.Add(Item);
			Extra -= Amount;
		}
	}
	for (const auto& Pair : Before.Items)
	{
		const int64 Used = Pair.Value - After.Items.FindRef(Pair.Key);
		if (Used > 0) Debit(Pair.Key, Used);
	}
	for (auto* Item : Prepared) Attach(*Item);
	return true;
}
