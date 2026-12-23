#include "Core/WorldPresetSubsystem.h"
#include "Core/FOLDLog.h"

#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Core/FOLDActorsDataStorage.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/Misc/FOLDParty.h"

bool UWorldPresetSubsystem::InitializeWorld(UWorld* World)
{
	if (!World || World->GetGameInstance() != GetGameInstance()) return false;
	auto* Storage = GetGameInstance()->GetSubsystem<UFOLDActorsDataStorage>();
	if (!Storage) return false;

	const FWorldPreset* Preset = Presets.Find(UFOLDStatics::GetMapPackage(*World));
	const bool bRestoringLocation = Preset != nullptr;
	bool bRestored = true;
	TSet<FGuid> Pending = GlobalID;
	if (Preset) Pending.Append(Preset->GameplayActorsID);

	// Spawning a replacement during FActorIterator traversal could visit it a second time.
	TArray<TWeakObjectPtr<AActor>> Existing;
	TSet<FGuid> Seen;
	for (FActorIterator It(World); It; ++It)
	{
		const auto* Identity = It->FindComponentByClass<UFOLDIdentityComponent>();
		if (!Identity) continue;
		const FGuid ID = Identity->GetID();
		if (!ID.IsValid() || Seen.Contains(ID))
		{
			UE_LOG(LogFOLDWorld, Error, TEXT("Invalid or duplicate map identity %s on %s"), *ID.ToString(), *It->GetName());
			return false;
		}
		Seen.Add(ID);
		Existing.Add(*It);
	}

	for (const auto& Entry : Existing)
	{
		AActor* Actor = Entry.Get();
		auto* Identity = Actor ? Actor->FindComponentByClass<UFOLDIdentityComponent>() : nullptr;
		if (!Identity) continue;
		const FGuid ID = Identity->GetID();
		if (Pending.Remove(ID))
		{
			if (AActor* Restored = Storage->RestoreActor(Actor))
			{
				Identity = Restored->FindComponentByClass<UFOLDIdentityComponent>();
			}
			else
			{
				UE_LOG(LogFOLDWorld, Warning, TEXT("Cannot restore %s, keeping map defaults"), *ID.ToString());
			}
		}
		else if (bRestoringLocation)
		{
			Actor->Destroy();
			continue;
		}
		if (!IsValid(Identity) || !Identity->RegisterActor()) return false;
	}

	for (const FGuid& ID : Pending)
	{
		AActor* Spawned = Storage->SpawnActorAndRestore(ID);
		if (auto* Identity = IsValid(Spawned) ? Spawned->FindComponentByClass<UFOLDIdentityComponent>() : nullptr)
		{
			if (!Identity->RegisterActor()) return false;
		}
		else
		{
			bRestored = false;
			UE_LOG(LogFOLDWorld, Error, TEXT("Failed to restore %s in %s"), *ID.ToString(), *World->GetName());
		}
	}
	return bRestored;
}

bool UWorldPresetSubsystem::MakePresetFromWorld(UWorld* World, bool bWritePlayerPartyToPreset)
{
	if (bCapturing || !World || World->GetGameInstance() != GetGameInstance()) return false;
	TGuardValue<bool> Guard(bCapturing, true);
	auto* Storage = GetGameInstance()->GetSubsystem<UFOLDActorsDataStorage>();
	const UFOLDParty* Party = UFOLDStatics::GetPlayerParty(World);
	if (!Storage || (!Party && !bWritePlayerPartyToPreset)) return false;

	FWorldPreset Preset;
	TSet<FGuid> Travellers;
	TMap<FGuid, TWeakObjectPtr<AActor>> Actors;
	for (FActorIterator It(World); It; ++It)
	{
		const auto* Identity = It->FindComponentByClass<UFOLDIdentityComponent>();
		if (!Identity) continue;
		const FGuid ID = Identity->GetID();
		if (!ID.IsValid() || Actors.Contains(ID))
		{
			UE_LOG(LogFOLDWorld, Error, TEXT("Invalid or duplicate identity %s on %s"), *ID.ToString(), *It->GetName());
			return false;
		}
		Actors.Add(ID, *It);
		if (!bWritePlayerPartyToPreset && Party->ContainsMember(ID)) Travellers.Add(ID);
		else Preset.GameplayActorsID.Add(ID);
	}
	if (!Storage->StoreActors(Actors)) return false;
	GlobalID = MoveTemp(Travellers);
	Presets.Add(UFOLDStatics::GetMapPackage(*World), MoveTemp(Preset));
	return true;
}
