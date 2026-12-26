#include "Core/WorldPresetSubsystem.h"
#include "Core/FOLDLog.h"
#include "Core/FOLDWorldRestore.h"

#include "EngineUtils.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Core/FOLDActorsDataStorage.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/Misc/FOLDParty.h"

bool UWorldPresetSubsystem::InitializeWorld(UWorld& World, FString& OutError)
{
	auto* Storage = GetGameInstance()->GetSubsystem<UFOLDActorsDataStorage>();
	if (bProcessing || World.GetGameInstance() != GetGameInstance() || !Storage)
	{
		OutError = TEXT("World snapshot storage unavailable or already in use");
		return false;
	}
	TGuardValue<bool> Guard(bProcessing, true);
	const auto* Preset = Presets.Find(UFOLDStatics::GetMapPackage(World));
	return FFOLDWorldRestore::Apply(World, Preset, GlobalID, *Storage, OutError);
}

bool UWorldPresetSubsystem::MakePresetFromWorld(UWorld* World, bool bWritePlayerPartyToPreset)
{
	if (bProcessing || !World || World->GetGameInstance() != GetGameInstance()) return false;
	TGuardValue<bool> Guard(bProcessing, true);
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
