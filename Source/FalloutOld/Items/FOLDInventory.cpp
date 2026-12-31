#include "Items/FOLDInventory.h"

#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Rules/FOLDRuleScope.h"

bool UFOLDInventory::CanAccept(const UFOLDItemInstance* Item) const
{
	const auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	return !bUpdating && Registry && Registry->Owns(GetTypedOuter<UFOLDCharacterInstance>()) && Registry->Owns(Item)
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
	return !Item.bTransferring && Type && !Equipment.SlotOf(&Item).IsValid();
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

UFOLDItemInstance* UFOLDInventory::FindStack(FGuid ID) const
{
	if (ID.IsValid())
		for (const auto& Entry : Stacks)
			if (IsValid(Entry) && Entry->GetInstanceID() == ID) return Entry;
	return nullptr;
}

bool UFOLDInventory::PayFor(UFOLDItemDefinition* ItemType, int64 Amount, TFunctionRef<bool()> Apply)
{
	if (!CanConsume(ItemType, Amount)) return false;
	TGuardValue<bool> Update(bUpdating, true);
	if (!Apply()) return false;
	Debit(ItemType, Amount);
	return true;
}

bool UFOLDInventory::UseOne(UFOLDItemInstance* Stack, TFunctionRef<bool()> Apply)
{
	auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	if (!CanUse(Stack) || Stack->Quantity <= 0 || !Registry || !Registry->Owns(Stack)
		|| !CanConsume(Cast<UFOLDItemDefinition>(Stack->GetDefinition()), 1)) return false;

	TGuardValue<bool> Update(bUpdating, true);
	TGuardValue<bool> Transfer(Stack->bTransferring, true);
	if (!Apply()) return false;
	if (Stack->Quantity > 1) --Stack->Quantity;
	else
	{
		Detach(*Stack);
		Stack->bTransferring = false;
		verify(Registry->ReleaseItem(Stack));
	}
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

bool UFOLDInventory::CanSplit(const UFOLDItemInstance* Stack) const
{
	if (!CanUse(Stack) || Stack->Quantity <= 1 || Stack->Rounds != 0 || Stack->Fragment<UFOLDWeaponFragment>()) return false;
	const auto* Type = CastChecked<UFOLDItemDefinition>(Stack->GetDefinition());
	FFOLDRuleScope Scope(GetTypedOuter<UFOLDCharacterInstance>());
	return !Type->bProtectedCargo && Stack->Quantity <= Type->MaxStackSize && Type->Allows(EFOLDItemOperation::Exchange, Scope);
}

UFOLDItemInstance* UFOLDInventory::Split(UFOLDItemInstance* Stack, int32 Amount)
{
	if (!CanSplit(Stack) || Amount < 1 || Amount >= Stack->Quantity) return nullptr;
	auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	if (!Registry || !Registry->Owns(Stack)) return nullptr;
	auto* Part = Registry->CreateItem(Cast<UFOLDItemDefinition>(Stack->GetDefinition()), Amount);
	if (!Part) return nullptr;
	Stack->Quantity -= Amount;
	Attach(*Part);
	return Part;
}

bool UFOLDInventory::CanMerge(const UFOLDItemInstance* Into, const UFOLDItemInstance* From) const
{
	if (Into == From || !CanUse(Into) || !CanUse(From) || Into->GetDefinition() != From->GetDefinition()
		|| Into->Rounds || From->Rounds || Into->Fragment<UFOLDWeaponFragment>()) return false;
	const auto* Type = CastChecked<UFOLDItemDefinition>(Into->GetDefinition());
	FFOLDRuleScope Scope(GetTypedOuter<UFOLDCharacterInstance>());
	return !Type->bProtectedCargo && Into->Quantity > 0 && Into->Quantity <= Type->MaxStackSize && From->Quantity > 0 && From->Quantity <= Type->MaxStackSize - Into->Quantity
		&& Type->Allows(EFOLDItemOperation::Exchange, Scope);
}

bool UFOLDInventory::Merge(UFOLDItemInstance* Into, UFOLDItemInstance* From)
{
	auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	if (!Registry || !Registry->Owns(Into) || !Registry->Owns(From) || !CanMerge(Into, From)) return false;
	const int32 N = From->Quantity;
	const int32 Index = Detach(*From);
	if (!Registry->ReleaseItem(From))
	{
		Attach(*From, Index);
		return false;
	}
	Into->Quantity += N;
	return true;
}

bool UFOLDInventory::Whole(const TArray<UFOLDItemInstance*>& Batch, FFOLDStackSelection& Lines) const
{
	for (auto* Item : Batch)
	{
		if (!IsValid(Item) || FindStack(Item->GetInstanceID()) != Item || Lines.Contains(Item->GetInstanceID())) return false;
		Lines.Add(Item->GetInstanceID(), FFOLDStackAmount{Item->Quantity, Item->Quantity});
	}
	return true;
}

bool UFOLDInventory::CanExchange(const UFOLDInventory* Other, const TArray<UFOLDItemInstance*>& Offer,
	const TArray<UFOLDItemInstance*>& Request) const
{
	FFOLDStackSelection Give, Receive;
	return IsValid(Other) && Whole(Offer, Give) && Other->Whole(Request, Receive) && CanTransfer(Other, Give, Receive);
}

bool UFOLDInventory::Exchange(UFOLDInventory* Other, const TArray<UFOLDItemInstance*>& Offer,
	const TArray<UFOLDItemInstance*>& Request)
{
	FFOLDStackSelection Give, Receive;
	return IsValid(Other) && Whole(Offer, Give) && Other->Whole(Request, Receive) && Transfer(Other, Give, Receive);
}

bool UFOLDInventory::CanTransfer(const UFOLDInventory* Other, const FFOLDStackSelection& Offer,
	const FFOLDStackSelection& Request) const
{
	const auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	if (!Registry || !IsValid(Other) || bUpdating || Other->bUpdating || this == Other || (Offer.IsEmpty() && Request.IsEmpty())
		|| !Registry->Owns(GetTypedOuter<UFOLDCharacterInstance>())
		|| !Registry->Owns(Other->GetTypedOuter<UFOLDCharacterInstance>())) return false;
	auto Validate = [&](const UFOLDInventory& From, const UFOLDInventory& To, const FFOLDStackSelection& Lines)
	{
		FFOLDRuleScope Scope(From.GetTypedOuter<UFOLDCharacterInstance>(), To.GetTypedOuter<UFOLDCharacterInstance>());
		for (const auto& Pair : Lines)
		{
			auto* Item = From.FindStack(Pair.Key);
			if (!Item || !Registry->Owns(Item) || !From.CanRemove(Item) || To.FindStack(Pair.Key)
				|| !Pair.Value.Matches(Item->Quantity)) return false;
			const auto* Type = CastChecked<UFOLDItemDefinition>(Item->GetDefinition());
			if (Item->Quantity > Type->MaxStackSize || !Type->Allows(EFOLDItemOperation::Exchange, Scope)
				|| (Pair.Value.Count < Item->Quantity && !From.CanSplit(Item))) return false;
		}
		return true;
	};
	return Validate(*this, *Other, Offer) && Validate(*Other, *this, Request)
		&& Load(Other, Offer, Request).Allowed() && Other->Load(this, Request, Offer).Allowed();
}

bool UFOLDInventory::Transfer(UFOLDInventory* Other, const FFOLDStackSelection& Offer, const FFOLDStackSelection& Request)
{
	if (!CanTransfer(Other, Offer, Request)) return false;
	auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	TGuardValue<bool> SourceLock(bUpdating, true);
	TGuardValue<bool> RecipientLock(Other->bUpdating, true);
	struct FLine
	{
		UFOLDInventory& From;
		UFOLDInventory& To;
		UFOLDItemInstance* Stack;
		UFOLDItemInstance* Part;
	};
	TArray<FLine> Moves;
	auto Prepare = [&](UFOLDInventory& From, UFOLDInventory& To, const FFOLDStackSelection& Lines)
	{
		for (const auto& Pair : Lines)
		{
			auto* Stack = From.FindStack(Pair.Key);
			if (!Stack || !Pair.Value.Matches(Stack->Quantity)) return false;
			UFOLDItemInstance* Part = nullptr;
			if (Pair.Value.Count < Stack->Quantity)
			{
				Part = Registry->CreateItem(CastChecked<UFOLDItemDefinition>(Stack->GetDefinition()), Pair.Value.Count);
				if (!Part) return false;
			}
			Moves.Add(FLine{From, To, Stack, Part});
		}
		return true;
	};
	if (!Prepare(*this, *Other, Offer) || !Prepare(*Other, *this, Request))
	{
		for (const auto& Line : Moves)
			if (Line.Part) verify(Registry->ReleaseItem(Line.Part));
		return false;
	}
	// Both sides validated. No allocations in the registry or callbacks between debits.
	for (const auto& Line : Moves)
	{
		if (Line.Part) Line.Stack->Quantity -= Line.Part->Quantity;
		else Line.From.Detach(*Line.Stack);
		Line.To.Attach(Line.Part ? *Line.Part : *Line.Stack);
	}
	return true;
}

bool UFOLDInventory::SupportsEquipment() const
{
	const auto* Owner = GetTypedOuter<UFOLDCharacterInstance>();
	return Owner && UFOLDCharacterFeaturesFragment::Supports(*Owner, UFOLDEquipmentUserComponent::StaticClass());
}

bool UFOLDInventory::SupportsWeapons() const
{
	const auto* Owner = GetTypedOuter<UFOLDCharacterInstance>();
	return Owner && UFOLDCharacterFeaturesFragment::Supports(*Owner, UFOLDWeaponUserComponent::StaticClass());
}

bool UFOLDInventory::FitsSlot(const UFOLDItemInstance* Item, FGameplayTag Slot) const
{
	return !bUpdating && CanRemove(Item) && Item->Quantity == 1 && SupportsEquipment()
		&& (!Item->Fragment<UFOLDWeaponFragment>() || SupportsWeapons()) && Equipment.ResolveSlot(*Item, Slot).IsValid();
}

bool UFOLDInventory::CanEquip(const UFOLDItemInstance* Item) const
{
	return CanEquipIn(Item, {});
}

bool UFOLDInventory::CanEquipIn(const UFOLDItemInstance* Item, FGameplayTag Slot) const
{
	if (!FitsSlot(Item, Slot)) return false;
	FFOLDRuleScope Scope(GetTypedOuter<UFOLDCharacterInstance>());
	return CastChecked<UFOLDItemDefinition>(Item->GetDefinition())->Allows(EFOLDItemOperation::Equip, Scope);
}

bool UFOLDInventory::Equip(UFOLDItemInstance* Item)
{
	return EquipIn(Item, {});
}

bool UFOLDInventory::EquipIn(UFOLDItemInstance* Item, FGameplayTag Slot)
{
	if (!CanEquipIn(Item, Slot)) return false;
	const auto Resolved = Equipment.ResolveSlot(*Item, Slot);
	Equipment.Slots.Add(Resolved, Item);
	TGuardValue<bool> Guard(bUpdating, true);
	GrantEquipment(*Item);
	if (Resolved == Equipment.ActiveHand()) ActiveHandChanged.Broadcast();
	EquipmentChanged.Broadcast();
	return true;
}

bool UFOLDInventory::RestoreEquipment(UFOLDItemInstance* Item, FGameplayTag Slot)
{
	if (AbilitySystem.IsValid() || !Slot.IsValid() || !FitsSlot(Item, Slot)) return false;
	Equipment.Slots.Add(Slot, Item);
	return true;
}

bool UFOLDInventory::SwitchHand()
{
	if (!CanSwitchHand()) return false;
	TGuardValue<bool> Guard(bUpdating, true);
	Equipment.bOffHand = !Equipment.bOffHand;
	ActiveHandChanged.Broadcast();
	EquipmentChanged.Broadcast();
	return true;
}

int32 UFOLDInventory::ReloadAmount() const
{
	const auto* Item = Equipment.Weapon();
	const auto* Gun = Item ? Item->Fragment<UFOLDWeaponFragment>() : nullptr;
	if (!Gun || !SupportsWeapons() || !Gun->Ammunition || Gun->Capacity <= Item->Rounds || !Gun->Ammunition->bAmmunition) return 0;
	const int32 Amount = static_cast<int32>(FMath::Min<int64>(Gun->Capacity - Item->Rounds, Count(Gun->Ammunition)));
	return CanConsume(Gun->Ammunition, Amount) ? Amount : 0;
}

bool UFOLDInventory::Reload()
{
	const int32 Amount = ReloadAmount();
	if (Amount <= 0) return false;
	auto* Item = Equipment.Weapon();
	Debit(Item->Fragment<UFOLDWeaponFragment>()->Ammunition, Amount);
	Item->Rounds += Amount;
	return true;
}

bool UFOLDInventory::Fire(UFOLDItemInstance* Weapon, int32 Rounds)
{
	if (bUpdating || !Weapon || Weapon != Equipment.Weapon() || !SupportsWeapons()
		|| !Weapon->Fragment<UFOLDWeaponFragment>() || Rounds < 1 || Weapon->Rounds < Rounds) return false;
	Weapon->Rounds -= Rounds;
	return true;
}

bool UFOLDInventory::ThrowWeapon(UFOLDItemInstance* Weapon)
{
	if (bUpdating || !Weapon || Weapon != Equipment.Weapon() || !SupportsWeapons()
		|| !Weapon->Fragment<UFOLDWeaponFragment>() || Weapon->Rounds != 0) return false;
	auto* Type = CastChecked<UFOLDItemDefinition>(Weapon->GetDefinition());
	FFOLDRuleScope Scope(GetTypedOuter<UFOLDCharacterInstance>());
	if (!Type->Allows(EFOLDItemOperation::Consume, Scope)) return false;
	TGuardValue<bool> Guard(bUpdating, true);
	const FGuid ID = Weapon->GetInstanceID();
	Equipment.Slots.Remove(Equipment.ActiveHand());
	Detach(*Weapon);
	verify(GetTypedOuter<UFOLDEntitySubsystem>()->ReleaseItem(Weapon));
	if (auto* ASC = AbilitySystem.Get()) ASC->RevokeAbilities(ID);
	ActiveHandChanged.Broadcast();
	EquipmentChanged.Broadcast();
	return true;
}

bool UFOLDInventory::Unequip(FGameplayTag Slot)
{
	TObjectPtr<UFOLDItemInstance> Removed;
	if (bUpdating || !Equipment.Slots.RemoveAndCopyValue(Slot, Removed)) return false;

	TGuardValue<bool> Guard(bUpdating, true);
	if (auto* ASC = AbilitySystem.Get()) ASC->RevokeAbilities(Removed->GetInstanceID());
	if (Slot == Equipment.ActiveHand()) ActiveHandChanged.Broadcast();
	EquipmentChanged.Broadcast();
	return true;
}

void UFOLDInventory::BindAbilities(UFOLDAbilitySystemComponent* Component)
{
	if (AbilitySystem.Get() == Component) return;
	TGuardValue<bool> Guard(bUpdating, true);
	const auto Previous = AbilitySystem;
	AbilitySystem = Component;
	for (const auto& Pair : Equipment.Slots)
	{
		if (Previous.IsValid()) Previous->RevokeAbilities(Pair.Value->GetInstanceID());
	}

	if (!Component) return;
	// Restore in a stable order even if the serialized map's iteration order changed.
	TArray<FGameplayTag> Slots;
	Equipment.Slots.GetKeys(Slots);
	Slots.Sort([](const FGameplayTag& A, const FGameplayTag& B)
	{
		return A.GetTagName().LexicalLess(B.GetTagName());
	});
	for (const auto& Slot : Slots)
	{
		if (!AbilitySystem.IsValid() || AbilitySystem.Get() != Component) break;
		GrantEquipment(*Equipment.Slots.FindChecked(Slot));
	}
}

void UFOLDInventory::GrantEquipment(UFOLDItemInstance& Item)
{
	const auto* Definition = CastChecked<UFOLDItemDefinition>(Item.GetDefinition());
	const auto* Grants = Item.Fragment<UFOLDGrantedAbilitiesFragment>();
	const auto* Set = Grants ? Grants->Set.Get() : Definition->Abilities.Get();
	if (Set && AbilitySystem.IsValid())
	{
		AbilitySystem->GrantAbilities(Item.GetInstanceID(), Item, Set->Abilities);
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
		else if (Equipment.SlotOf(Item.Get()).IsValid()) Out.Equipped.Add(Type);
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
