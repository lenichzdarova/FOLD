#include "Entities/FOLDEntity.h"

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDLoadout.h"
#include "Entities/FOLDEntityExtensionComponent.h"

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

AActor* UFOLDEntityInstance::GetRepresentation() const
{
	const auto* Link = Representation.Get();
	return Link ? Link->GetOwner() : nullptr;
}

bool UFOLDEntitySubsystem::Owns(const UFOLDEntityInstance* Instance) const
{
	return IsValid(Instance) && FindEntity(Instance->GetInstanceID()) == Instance;
}

bool UFOLDEntitySubsystem::ResetForNewGame()
{
	for (const auto& Entry : Instances)
	{
		const auto* Item = Cast<UFOLDItemInstance>(Entry.Value.Get());
		if (Entry.Value->GetRepresentation() || (Item && Item->bTransferring)) return false;
	}
	Instances.Reset();
	return true;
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
	return ResolveIndividual(ID, Definition, {});
}

UFOLDCharacterInstance* UFOLDEntitySubsystem::ResolveIndividual(FGuid ID, UFOLDCharacterDefinition* Definition,
	const FFOLDCharacterDraft& Draft, bool bOverrideProgression)
{
	if (!ID.IsValid() || (Definition && !IsValid(Definition))) return nullptr;
	if (auto* Entity = FindEntity(ID))
	{
		auto* Existing = Cast<UFOLDCharacterInstance>(Entity);
		if (!Existing || (Definition && Existing->Definition != Definition))
		{
			return nullptr;
		}
		return Existing;
	}

	FFOLDProgression Initial;
	FString Error;
	if (!UFOLDCharacterFeaturesFragment::Validate(Definition, Error)) return nullptr;
	if (Definition)
	{
		if (!Definition->BuildProgression(Initial, bOverrideProgression ? &Draft : nullptr)) return nullptr;
	}
	else if (bOverrideProgression || !GetDefault<UFOLDProgressionSettings>()->Initialize(Initial)) return nullptr;
	auto* Instance = NewObject<UFOLDCharacterInstance>(this);
	Instance->InstanceID = ID;
	Instance->Definition = Definition;
	Instance->Progression = MoveTemp(Initial);
	Instance->Snapshot.Individual = Draft.Personal;
	Instance->Snapshot.Individual.Identity.Name.TrimStartAndEndInline();
	if (!Instance->Snapshot.Individual.IsValid()) return nullptr;
	const auto Stats = Instance->ReadStats();
	const bool bDerive = !Definition || Definition->bDeriveResources;
	auto& State = Instance->Snapshot;
	State.Health = State.MaxHealth = bDerive ? Stats.StartingHealth : FMath::Max(1, Definition->InitialHealth);
	State.ActionPoints = State.MaxActionPoints = bDerive ? Stats.ActionPoints : FMath::Max(0, Definition->InitialActionPoints);
	Instances.Add(ID, Instance);
	const auto* Loadout = Definition ? Cast<UFOLDLoadoutFragment>(Definition->FindFragment(UFOLDLoadoutFragment::StaticClass())) : nullptr;
	if (Loadout && !Loadout->Initialize(*this, *Instance))
	{
		Instances.Remove(ID);
		return nullptr;
	}
	return Instance;
}

UFOLDItemInstance* UFOLDEntitySubsystem::FindItem(FGuid ID) const
{
	return Cast<UFOLDItemInstance>(FindEntity(ID));
}

UFOLDItemInstance* UFOLDEntitySubsystem::CreateItem(UFOLDItemDefinition* Definition, int32 Quantity)
{
	FGuid ID;
	do { ID = FGuid::NewGuid(); } while (Instances.Contains(ID));
	return ResolveItem(ID, Definition, Quantity);
}

UFOLDItemInstance* UFOLDEntitySubsystem::ResolveItem(FGuid ID, UFOLDItemDefinition* Definition, int32 InitialQuantity)
{
	if (!ID.IsValid()) return nullptr;
	if (auto* Existing = FindEntity(ID))
	{
		if (Definition && Existing->Definition != Definition) return nullptr;
		return Cast<UFOLDItemInstance>(Existing);
	}
	if (!IsValid(Definition) || InitialQuantity < 1 || InitialQuantity > Definition->MaxStackSize) return nullptr;
	auto* Item = NewObject<UFOLDItemInstance>(this);
	Item->InstanceID = ID;
	Item->Definition = Definition;
	Item->Quantity = InitialQuantity;
	Instances.Add(ID, Item);
	return Item;
}

bool UFOLDEntitySubsystem::ReleaseItem(UFOLDItemInstance* Item)
{
	if (!Owns(Item) || Item->GetRepresentation() || !Item->GroundMap.IsNone()
		|| Item->Holder.IsValid() || Item->bTransferring) return false;
	Instances.Remove(Item->GetInstanceID());
	Item->Quantity = 0;
	return true;
}
