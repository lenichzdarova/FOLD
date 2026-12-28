#include "Core/FOLDWorldRestore.h"

#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDActorRefSubsystem.h"
#include "Core/FOLDActorsDataStorage.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Entities/FOLDEntity.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "Items/FOLDItem.h"
#include "SaveGame/Serializer.h"
#include "Contracts/StorableObject.h"
#include "SaveGame/WorldPreset.h"

bool FFOLDWorldRestore::Apply(UWorld& InWorld, const FWorldPreset* Preset, const TSet<FGuid>& Travellers,
	const UFOLDActorsDataStorage& Storage, FString& OutError)
{
	OutError.Reset();
	auto* Registry = InWorld.GetSubsystem<UFOLDActorRefSubsystem>();
	if (!Registry || InWorld.HasBegunPlay())
	{
		OutError = TEXT("Restoration requires a world with a role registry before BeginPlay");
		return false;
	}

	FFOLDWorldRestore Transaction(InWorld);
	if (!Transaction.Plan(Preset, Travellers, Storage))
	{
		OutError = MoveTemp(Transaction.Error);
		return false;
	}
	if (!Transaction.Restore() || !Transaction.CollectRoles() || !Transaction.RetireObsolete())
	{
		OutError = MoveTemp(Transaction.Error);
		if (!Transaction.Rollback()) OutError += TEXT(" (rollback incomplete, reload the map)");
		return false;
	}

	Transaction.Commit(*Registry);
	return true;
}

bool FFOLDWorldRestore::Plan(const FWorldPreset* Preset, const TSet<FGuid>& Travellers,
	const UFOLDActorsDataStorage& Storage)
{
	TMap<FGuid, AActor*> Existing;
	for (FActorIterator It(&World); It; ++It)
	{
		TInlineComponentArray<UFOLDIdentityComponent*> Identities(*It);
		if (Identities.IsEmpty()) continue;
		const FGuid ID = Identities[0]->GetID();
		if (Identities.Num() != 1 || !ID.IsValid() || Existing.Contains(ID))
		{
			Error = FString::Printf(TEXT("Invalid or duplicate map identity %s on %s"), *ID.ToString(), *It->GetName());
			return false;
		}
		Existing.Add(ID, *It);
	}

	TSet<FGuid> Required = Travellers;
	if (Preset)
	{
		Required.Append(Preset->GameplayActorsID);
		if (Required.Num() != Travellers.Num() + Preset->GameplayActorsID.Num())
		{
			Error = TEXT("A travelling actor also belongs to this location");
			return false;
		}
	}

	// Copy only this location. Never spawn or destroy while enumerating the world.
	for (const FGuid& ID : Required)
	{
		auto& Entry = Entries.AddDefaulted_GetRef();
		Entry.ID = ID;
		Entry.Saved = Storage.GetActorData(ID);
		if (!ID.IsValid() || !Entry.Saved->IsRestorable())
		{
			Error = FString::Printf(TEXT("Missing or invalid actor snapshot %s"), *ID.ToString());
			return false;
		}
		AActor* Actor = Existing.FindRef(ID);
		if (Actor && Actor->GetClass() == Entry.Saved->ActorSubtype.Get())
		{
			Entry.Actor = Actor;
			Existing.Remove(ID);
		}
		else
		{
			Entry.bSpawning = true;
		}
	}

	for (const auto& Pair : Existing)
	{
		// On first visit keep authored actors, except for replacements of travellers.
		if (Preset || Required.Contains(Pair.Key))
		{
			if (!Pair.Value->HasAuthority() || Pair.Value->IsActorBeingDestroyed() || Pair.Value == World.GetWorldSettings())
			{
				Error = FString::Printf(TEXT("Cannot retire map actor %s"), *Pair.Key.ToString());
				return false;
			}
			Obsolete.Add(Pair.Value);
			continue;
		}
		auto& Entry = Entries.AddDefaulted_GetRef();
		Entry.ID = Pair.Key;
		Entry.Actor = Pair.Value;
	}
	Entries.Sort([](const FEntry& A, const FEntry& B) { return A.ID < B.ID; });
	return true;
}

bool FFOLDWorldRestore::Spawn(FEntry& Entry)
{
	const auto& Saved = Entry.Saved.GetValue();
	auto* Actor = World.SpawnActorDeferred<AActor>(Saved.ActorSubtype, Saved.Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!IsValid(Actor)) return false;
	Entry.Actor = Actor;
	if (auto* Identity = Actor->FindComponentByClass<UFOLDIdentityComponent>()) Identity->SetID(Entry.ID);

	auto* Instance = World.GetGameInstance();
	auto* Registry = Instance ? Instance->GetSubsystem<UFOLDEntitySubsystem>() : nullptr;
	if (auto* Character = Cast<AFOLDCharacter>(Actor))
	{
		auto* Entity = Registry ? Registry->FindCharacter(Entry.ID) : nullptr;
		if (!Entity) return false;
		Character->Template = Cast<UFOLDCharacterDefinition>(Entity->GetDefinition());
	}
	else if (auto* ItemActor = Cast<AFOLDItemActor>(Actor))
	{
		auto* Item = Registry ? Registry->FindItem(Entry.ID) : nullptr;
		if (!Item) return false;
		ItemActor->ItemDefinition = Cast<UFOLDItemDefinition>(Item->GetDefinition());
	}
	Actor->FinishSpawning(Saved.Transform);
	return Entry.Actor.IsValid();
}

bool FFOLDWorldRestore::QueueWrite(UObject* Target, const TArray<uint8>& Bytes, bool bExisting)
{
	if (!IsValid(Target)) return false;
	auto& Write = Writes.AddDefaulted_GetRef();
	Write.Target = Target;
	// Entries and their component arrays are stable once planning has finished.
	Write.Source = &Bytes;
	return !bExisting || (Serializer::SerializeObject(Target, Write.Original) && Write.Target.IsValid());
}

bool FFOLDWorldRestore::Prepare(FEntry& Entry)
{
	if (Entry.bSpawning && !Spawn(Entry)) return false;
	auto* Actor = Entry.Actor.Get();
	if (!Actor) return false;
	const auto& Saved = Entry.Saved.GetValue();
	Entry.OriginalTransform = Actor->GetActorTransform();
	Entry.bCaptured = true;
	if (!QueueWrite(Actor, Saved.SerializedData, !Entry.bSpawning)) return false;

	for (const auto& Record : Saved.Components)
	{
		if (!Entry.Actor.IsValid()) return false;
		auto* Object = FindObjectFast<UObject>(Actor, Record.ComponentName);
		auto* Component = Cast<UActorComponent>(Object);
		if (!Object && Record.bRuntimeComponent)
		{
			Component = NewObject<UActorComponent>(Actor, Record.ComponentSubtype.Get(), Record.ComponentName);
			AddedComponents.Add(Component);
			Actor->AddInstanceComponent(Component);
			Actor->FinishAddComponent(Component, false, FTransform::Identity);
		}
		if (!Entry.Actor.IsValid() || !IsValid(Component) || Component->GetClass() != Record.ComponentSubtype.Get()
			|| Component->GetOwner() != Actor || !Actor->GetComponents().Contains(Component)) return false;
		if (Entry.bSpawning)
		{
			// Blueprint and instance components may appear only after construction.
			if (auto* Identity = Cast<UFOLDIdentityComponent>(Component)) Identity->SetID(Entry.ID);
		}
		if (!QueueWrite(Component, Record.SerializedData, Object && !Entry.bSpawning)) return false;
	}
	return true;
}

bool FFOLDWorldRestore::Restore()
{
	// Resolve every component and capture original values before the first read.
	for (auto& Entry : Entries)
	{
		if (Entry.Saved.IsSet() && !Prepare(Entry))
		{
			Error = FString::Printf(TEXT("Cannot prepare actor or components for %s"), *Entry.ID.ToString());
			return false;
		}
	}
	for (auto& Write : Writes)
	{
		auto* Target = Write.Target.Get();
		// A reader can modify properties before reporting an archive error.
		Write.bApplied = true;
		if (!Target || !Serializer::DeserializeObject(Target, *Write.Source) || !Write.Target.IsValid())
		{
			Error = FString::Printf(TEXT("Invalid snapshot bytes for %s"), *GetNameSafe(Write.Target.Get()));
			return false;
		}
	}
	for (auto& Entry : Entries)
	{
		if (!Entry.Saved.IsSet()) continue;
		auto* Actor = Entry.Actor.Get();
		if (!Actor)
		{
			Error = TEXT("Actor lost during restore");
			return false;
		}
		const auto& Transform = Entry.Saved->Transform;
		if (Actor->GetActorTransform().Equals(Transform)) continue;
		Actor->SetActorTransform(Transform, false, nullptr, ETeleportType::TeleportPhysics);
		if (!Entry.Actor.IsValid() || !Actor->GetActorTransform().Equals(Transform))
		{
			Error = FString::Printf(TEXT("Cannot position actor %s"), *Entry.ID.ToString());
			return false;
		}
	}
	return true;
}

bool FFOLDWorldRestore::CollectRoles()
{
	for (const auto& Write : Writes)
	{
		if (!Write.Target.IsValid())
		{
			Error = TEXT("A restored object was removed before publication");
			return false;
		}
	}
	for (const auto& Entry : Entries)
	{
		const auto* Actor = Entry.Actor.Get();
		if (!Actor || Actor->IsActorBeingDestroyed())
		{
			Error = FString::Printf(TEXT("Lost actor %s before publication"), *Entry.ID.ToString());
			return false;
		}
		TInlineComponentArray<UFOLDIdentityComponent*> Identities(Actor);
		if (Identities.Num() != 1 || !IsValid(Identities[0]) || Identities[0]->GetID() != Entry.ID)
		{
			Error = FString::Printf(TEXT("Restored actor identity changed for %s"), *Entry.ID.ToString());
			return false;
		}
		const auto Tag = Identities[0]->GetTag();
		if (!Tag.IsValid()) continue;
		if (Roles.Contains(Tag))
		{
			Error = FString::Printf(TEXT("Duplicate world role %s"), *Tag.ToString());
			return false;
		}
		Roles.Add(Tag, Identities[0]);
	}
	return true;
}

bool FFOLDWorldRestore::RetireObsolete()
{
	// The last destructive step. No archive reads, spawning or role validation follow.
	for (const auto& Old : Obsolete)
	{
		auto* Actor = Old.Get();
		if (Actor && !Actor->IsActorBeingDestroyed() && !Actor->Destroy())
		{
			Error = TEXT("Engine refused to retire a map actor, reload the map");
			return false;
		}
	}
	return true;
}

void FFOLDWorldRestore::Commit(UFOLDActorRefSubsystem& Registry)
{
	Registry.ActorRefs = MoveTemp(Roles);
	if (auto* Player = Registry.ActorRefs.FindRef(FOLDTags::Player.GetTag()).Get())
	{
		if (auto* Party = UFOLDStatics::GetPlayerParty(&World)) Party->BindPlayer(Player->GetID());
	}

	// Blueprint notifications can start gameplay and destroy other actors. They
	// are notifications of a committed world, never part of validation or undo.
	for (const auto& Entry : Entries)
	{
		auto* Actor = Entry.Actor.Get();
		if (Actor && !Actor->IsActorBeingDestroyed() && Actor->Implements<UStorableObject>())
			IStorableObject::Execute_PostLoadInit(Actor);
	}
}

bool FFOLDWorldRestore::Rollback()
{
	bool bComplete = !Obsolete.ContainsByPredicate([](const auto& Old) { return !Old.IsValid(); });
	for (int32 Index = Writes.Num() - 1; Index >= 0; --Index)
	{
		const auto& Write = Writes[Index];
		if (!Write.bApplied || Write.Original.IsEmpty()) continue;
		auto* Target = Write.Target.Get();
		if (!Target || !Serializer::DeserializeObject(Target, Write.Original)) bComplete = false;
	}
	for (const auto& Added : AddedComponents)
	{
		if (auto* Component = Added.Get())
		{
			// Free the saved name immediately so a retry need not wait for GC.
			if (!Component->Rename(nullptr, nullptr, REN_DontCreateRedirectors | REN_NonTransactional)) bComplete = false;
			Component->DestroyComponent();
		}
	}
	for (const auto& Entry : Entries)
	{
		auto* Actor = Entry.Actor.Get();
		if (Entry.bSpawning)
		{
			if (Actor && !Actor->Destroy()) bComplete = false;
			continue;
		}
		if (!Actor)
		{
			bComplete = false;
			continue;
		}
		if (Entry.bCaptured && !Actor->GetActorTransform().Equals(Entry.OriginalTransform))
		{
			Actor->SetActorTransform(Entry.OriginalTransform, false, nullptr, ETeleportType::TeleportPhysics);
			if (!Entry.Actor.IsValid() || !Actor->GetActorTransform().Equals(Entry.OriginalTransform)) bComplete = false;
		}
	}
	return bComplete;
}
