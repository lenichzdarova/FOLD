#include "Entities/FOLDEntity.h"

#include "Character/FOLDCharacterInstance.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Items/FOLDItem.h"
#include "Core/FOLDLog.h"

UFOLDEntityFragment* UFOLDEntityDefinition::FindFragment(TSubclassOf<UFOLDEntityFragment> Type) const
{
	if (!Type) return nullptr;
	for (const auto& Fragment : Fragments)
	{
		if (IsValid(Fragment) && Fragment->IsA(Type)) return Fragment.Get();
	}
	return nullptr;
}

FPrimaryAssetId UFOLDEntityInstance::GetDefinitionID() const
{
	return Definition ? Definition->GetPrimaryAssetId() : FPrimaryAssetId();
}

UFOLDEntityInstance* UFOLDEntitySubsystem::FindEntity(FGuid ID) const
{
	return Instances.FindRef(ID).Get();
}

UFOLDCharacterInstance* UFOLDEntitySubsystem::FindCharacter(FGuid ID) const
{
	return Cast<UFOLDCharacterInstance>(FindEntity(ID));
}

UFOLDCharacterInstance* UFOLDEntitySubsystem::ResolveCharacter(FGuid ID, UFOLDCharacterDefinition* Definition)
{
	if (!ID.IsValid()) return nullptr;
	if (auto* Entity = FindEntity(ID))
	{
		auto* Existing = Cast<UFOLDCharacterInstance>(Entity);
		if (!Existing || (Definition && Existing->Definition != Definition))
		{
			UE_LOG(LogFOLDEntity, Error, TEXT("Conflicting entity for GUID %s"), *ID.ToString());
			return nullptr;
		}
		return Existing;
	}

	auto* Instance = NewObject<UFOLDCharacterInstance>(this);
	Instance->InstanceID = ID;
	Instance->Definition = Definition;
	if (Definition)
	{
		auto& State = Instance->Snapshot;
		State.Health = State.MaxHealth = FMath::Max(1, Definition->InitialHealth);
		State.ActionPoints = State.MaxActionPoints = FMath::Max(0, Definition->InitialActionPoints);
	}
	Instances.Add(ID, Instance);
	return Instance;
}

UFOLDItemInstance* UFOLDEntitySubsystem::CreateItem(UFOLDItemDefinition* Definition, int32 Quantity)
{
	if (!IsValid(Definition) || Quantity < 1 || Quantity > Definition->MaxStackSize) return nullptr;
	auto* Item = NewObject<UFOLDItemInstance>(this);
	do { Item->InstanceID = FGuid::NewGuid(); } while (Instances.Contains(Item->InstanceID));
	Item->Definition = Definition;
	Item->SetQuantity(Quantity);
	Instances.Add(Item->InstanceID, Item);
	return Item;
}

void UFOLDEntitySubsystem::ReleaseItem(UFOLDItemInstance* Item)
{
	if (Item && FindEntity(Item->InstanceID) == Item) Instances.Remove(Item->InstanceID);
}
