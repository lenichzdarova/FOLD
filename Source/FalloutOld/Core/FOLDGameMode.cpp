#include "Core/FOLDGameMode.h"

#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDActorRefSubsystem.h"
#include "Core/FOLDAssetManager.h"
#include "Core/FOLDCampaignSubsystem.h"
#include "Core/FOLDGameState.h"
#include "Core/FOLDLog.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/WorldPresetSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Travel/LevelTransitionSubsystem.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "Travel/PlayerSpawnZone.h"
#include "UI/FOLDHUD.h"

AFOLDGameMode::AFOLDGameMode()
{
	bUseSeamlessTravel = true;
	GameStateClass = AFOLDGameState::StaticClass();
	HUDClass = AFOLDHUD::StaticClass();
}

void AFOLDGameMode::InitGameState()
{
	// The prototype GameMode Blueprint still points at BP_HUD, which creates a second viewport UI.
	if (!HUDClass || !HUDClass->IsChildOf(AFOLDHUD::StaticClass()))
	{
		HUDClass = AFOLDHUD::StaticClass();
	}
	Super::InitGameState();
	auto CancelPendingRequests = [this]()
	{
		auto* Instance = GetGameInstance();
		if (!Instance) return;
		if (auto* Travel = Instance->GetSubsystem<ULevelTransitionSubsystem>()) Travel->CancelPending();
		if (auto* Saves = Instance->GetSubsystem<UPersistentDataSubsystem>()) Saves->ClearPending();
	};
	auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	const auto* Assets = Cast<UFOLDAssetManager>(UAssetManager::GetIfInitialized());
	if (!Manager || !Assets)
	{
		CancelPendingRequests();
		UE_LOG(LogFOLDWorld, Error, TEXT("FOLD requires AFOLDGameState and UFOLDAssetManager"));
		return;
	}
	// InitGameState is also called on level reset. Never restore an active world twice.
	if (Manager->GetState() != EFOLDExperienceState::Unloaded) return;
	const FName MapPackage = UFOLDStatics::GetMapPackage(*GetWorld());
	if (!Manager->Prepare(*Assets, MapPackage, OptionsString,
		[this](const UFOLDExperienceDefinition& Definition, FString& Error)
		{
			return ConfigureWorld(Definition, Error);
		}))
	{
		CancelPendingRequests();
		UE_LOG(LogFOLDWorld, Error, TEXT("Cannot prepare %s: %s"), *MapPackage.ToString(), *Manager->GetFailureReason());
	}
}

bool AFOLDGameMode::ConfigureWorld(const UFOLDExperienceDefinition& Experience, FString& OutError)
{
	UWorld* World = GetWorld();
	UGameInstance* Instance = GetGameInstance();
	auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>();
	if (!Instance || !Modes)
	{
		OutError = TEXT("Missing game instance or play mode subsystem");
		return false;
	}
	if (Modes->GetMode() != Experience.InitialMode && !Modes->SetMode(Experience.InitialMode))
	{
		OutError = TEXT("Cannot set the initial play mode");
		return false;
	}

	auto* Travel = Instance->GetSubsystem<ULevelTransitionSubsystem>();
	auto* Saves = Instance->GetSubsystem<UPersistentDataSubsystem>();
	if (Saves && Saves->HasPendingLoad())
	{
		if (Travel) Travel->CancelPending();
		if (!Saves->CommitLoad(*World, OptionsString))
		{
			OutError = TEXT("Could not install the requested campaign");
			return false;
		}
		return true;
	}
	if (!Experience.bUseCampaign)
	{
		if (Travel) Travel->CancelPending();
		return true;
	}

	auto* Campaign = Instance->GetSubsystem<UFOLDCampaignSubsystem>();
	auto* Presets = Instance->GetSubsystem<UWorldPresetSubsystem>();
	if (!Campaign || !Presets)
	{
		OutError = TEXT("Missing campaign or world preset subsystem");
		return false;
	}
	Campaign->EnsureStarted();
	if (!Presets->InitializeWorld(World))
	{
		OutError = TEXT("Could not restore the world snapshot");
		return false;
	}
	// Only a successfully restored campaign can consume elapsed time and scheduled events.
	FGameplayTag SpawnTag;
	if (Travel && !Travel->CommitArrival(*World, SpawnTag))
	{
		OutError = TEXT("Cannot advance campaign time for the requested journey");
		return false;
	}
	if (SpawnTag.IsValid())
	{
		auto* Registry = World->GetSubsystem<UFOLDActorRefSubsystem>();
		auto* Zone = Registry ? Cast<APlayerSpawnZone>(Registry->GetActorByTag(SpawnTag)) : nullptr;
		if (IsValid(Zone)) Zone->MovePlayerActorsToSpawnZone();
		else UE_LOG(LogFOLDWorld, Warning, TEXT("Spawn zone %s missing in %s, keeping the restored position"),
			*SpawnTag.ToString(), *World->GetName());
	}
	return true;
}

void AFOLDGameMode::StartPlay()
{
	auto CancelPendingRequests = [this]()
	{
		auto* Instance = GetGameInstance();
		if (!Instance) return;
		if (auto* Travel = Instance->GetSubsystem<ULevelTransitionSubsystem>()) Travel->CancelPending();
		if (auto* Saves = Instance->GetSubsystem<UPersistentDataSubsystem>()) Saves->ClearPending();
	};
	auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	if (bStartingPlay || !Manager || Manager->GetState() != EFOLDExperienceState::Prepared) return;

	TGuardValue<bool> Guard(bStartingPlay, true);
	Super::StartPlay();
	// BeginPlay can initiate travel. Only announce the same, still active world.
	if (IsValid(Manager) && GetWorld() && GetWorld()->HasBegunPlay()
		&& Manager == UFOLDExperienceManagerComponent::Find(GetWorld()))
	{
		Manager->CompleteStartup();
	}
}
