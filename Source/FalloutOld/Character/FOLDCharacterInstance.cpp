#include "Character/FOLDCharacterInstance.h"

#include "AbilitySystemComponent.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "Items/FOLDItem.h"

void UFOLDCharacterInstance::Capture(const UAbilitySystemComponent& ASC)
{
	Snapshot.MaxHealth = ASC.GetNumericAttributeBase(UFOLDHealthSet::GetMaxHealthAttribute());
	Snapshot.Health = ASC.GetNumericAttributeBase(UFOLDHealthSet::GetCurrentHealthAttribute());
	Snapshot.MaxActionPoints = ASC.GetNumericAttributeBase(UFOLDActionPointSet::GetMaxPointsAttribute());
	Snapshot.ActionPoints = ASC.GetNumericAttributeBase(UFOLDActionPointSet::GetCurrentPointsAttribute());
}

void UFOLDCharacterInstance::Apply(UAbilitySystemComponent& ASC) const
{
	ASC.SetNumericAttributeBase(UFOLDHealthSet::GetMaxHealthAttribute(), Snapshot.MaxHealth);
	ASC.SetNumericAttributeBase(UFOLDHealthSet::GetCurrentHealthAttribute(), Snapshot.Health);
	ASC.SetNumericAttributeBase(UFOLDActionPointSet::GetMaxPointsAttribute(), Snapshot.MaxActionPoints);
	ASC.SetNumericAttributeBase(UFOLDActionPointSet::GetCurrentPointsAttribute(), Snapshot.ActionPoints);
}

bool UFOLDCharacterInstance::CanAccept(const UFOLDItemInstance* Item) const
{
	const auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	return Registry && Registry->Owns(this) && Registry->Owns(Item) && !Item->Holder.IsValid()
		&& Item->Quantity > 0 && !Item->bTransferring;
}

void UFOLDCharacterInstance::AttachItem(UFOLDItemInstance& Item, int32 Index)
{
	Item.Holder = GetInstanceID();
	if (Index == INDEX_NONE) Inventory.Add(&Item);
	else Inventory.Insert(&Item, FMath::Min(Index, Inventory.Num()));
}

bool UFOLDCharacterInstance::AddItem(UFOLDItemInstance* Item)
{
	if (!CanAccept(Item) || !Item->GroundMap.IsNone() || Item->GetRepresentation()) return false;
	AttachItem(*Item);
	return true;
}

int32 UFOLDCharacterInstance::DetachItem(UFOLDItemInstance& Item)
{
	if (Item.Holder != GetInstanceID()) return INDEX_NONE;
	const int32 Index = Inventory.IndexOfByKey(&Item);
	if (Index != INDEX_NONE)
	{
		Inventory.RemoveAt(Index);
		Item.Holder.Invalidate();
	}
	return Index;
}

int64 UFOLDCharacterInstance::CountItems(const UFOLDItemDefinition* ItemType) const
{
	int64 Count = 0;
	for (const auto& Stack : Inventory)
	{
		if (Stack && Stack->GetDefinition() == ItemType) Count += Stack->GetQuantity();
	}
	return Count;
}

bool UFOLDCharacterInstance::ConsumeItems(UFOLDItemDefinition* ItemType, int64 Amount)
{
	auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	if (!Registry || !Registry->Owns(this) || !IsValid(ItemType) || Amount <= 0 || CountItems(ItemType) < Amount)
		return false;

	for (int32 Index = Inventory.Num() - 1; Index >= 0 && Amount > 0; --Index)
	{
		auto* Stack = Inventory[Index].Get();
		if (!Stack || Stack->GetDefinition() != ItemType) continue;
		const int32 Used = static_cast<int32>(FMath::Min<int64>(Stack->Quantity, Amount));
		Amount -= Used;
		if (Used == Stack->Quantity)
		{
			Inventory.RemoveAt(Index);
			Stack->Holder.Invalidate();
			verify(Registry->ReleaseItem(Stack));
		}
		else Stack->Quantity -= Used;
	}
	return true;
}
