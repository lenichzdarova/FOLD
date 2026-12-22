#include "Core/WorldPresetSubsystem.h"
#include "Core/FOLDLog.h"

#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "Core/FOLDActorsDataStorage.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/Misc/FOLDParty.h"

void UWorldPresetSubsystem::InitializeWorld(UWorld* World)
{
	if (!World) return;
	if (const FWorldPreset* Preset = Presets.Find(World->GetName()))
	{
		ApplyPresetToWorld(World, *Preset);
	}
	else
	{
		RestoreWorld(World, nullptr);
	}
}

void UWorldPresetSubsystem::ApplyPresetToWorld(UWorld* World, const FWorldPreset& Preset) const
{
	RestoreWorld(World, &Preset);
}

void UWorldPresetSubsystem::RestoreWorld(UWorld* World, const FWorldPreset* Preset) const
{
	if (!World || !World->GetGameInstance()) return;
	auto* Storage = World->GetGameInstance()->GetSubsystem<UFOLDActorsDataStorage>();
	if (!Storage) return;

	TSet<FGuid> Pending = GlobalID;
	if (Preset) Pending.Append(Preset->GameplayActorsID);

	// Spawning a replacement during FActorIterator traversal could visit it a second time.
	TArray<TWeakObjectPtr<AActor>> Existing;
	for (FActorIterator It(World); It; ++It)
	{
		if (It->FindComponentByClass<UFOLDIdentityComponent>()) Existing.Add(*It);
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
		else if (Preset)
		{
			Actor->Destroy();
			continue;
		}
		if (IsValid(Identity)) Identity->RegisterActor();
	}

	for (const FGuid& ID : Pending)
	{
		AActor* Spawned = Storage->SpawnActorAndRestore(ID);
		if (auto* Identity = IsValid(Spawned) ? Spawned->FindComponentByClass<UFOLDIdentityComponent>() : nullptr)
		{
			Identity->RegisterActor();
		}
		else
		{
			UE_LOG(LogFOLDWorld, Error, TEXT("Failed to restore %s in %s"), *ID.ToString(), *World->GetName());
		}
	}
}

void UWorldPresetSubsystem::MakePresetFromWorld(UWorld* World, bool bWritePlayerPartyToPreset)
{
	if (!World || !World->GetGameInstance()) return;
	auto* Storage = World->GetGameInstance()->GetSubsystem<UFOLDActorsDataStorage>();
	UFOLDParty* Party = UFOLDStatics::GetPlayerParty(World);
	if (!Storage || (!Party && !bWritePlayerPartyToPreset)) return;

	FWorldPreset Preset;
	TSet<FGuid> Travellers;
	for (FActorIterator It(World); It; ++It)
	{
		if (const auto* Identity = It->FindComponentByClass<UFOLDIdentityComponent>())
		{
			Storage->StoreActor(*It);
			if (!bWritePlayerPartyToPreset && Party->ContainsMember(Identity->GetID()))
			{
				Travellers.Add(Identity->GetID());
			}
			else
			{
				Preset.GameplayActorsID.Add(Identity->GetID());
			}
		}
	}
	GlobalID = MoveTemp(Travellers);
	Presets.Add(World->GetName(), MoveTemp(Preset));
}
