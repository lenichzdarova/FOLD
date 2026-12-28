#include "Core/FOLDGameMode.h"
#include "Core/FOLDPlayModeSubsystem.h"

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
#include "LoadingScreenManager.h"
#include "Travel/LevelTransitionSubsystem.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "Travel/PlayerSpawnZone.h"
#include "UI/FOLDHUD.h"
#include "PlayerController/FOLDPlayerController.h"

AFOLDGameMode::AFOLDGameMode()
{
	bUseSeamlessTravel = true;
	GameStateClass = AFOLDGameState::StaticClass();
	PlayerControllerClass = AFOLDPlayerController::StaticClass();
	// The player owns an isometric view. Party members keep their AI controllers.
	DefaultPawnClass = nullptr;
	HUDClass = AFOLDHUD::StaticClass();
}

void AFOLDGameMode::InitGameState()
{
	Super::InitGameState();
	auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	const auto* Assets = Cast<UFOLDAssetManager>(UAssetManager::GetIfInitialized());
	if (!Manager || !Assets) return RejectStartup(TEXT("FOLD requires AFOLDGameState and UFOLDAssetManager"));
	if (Assets->GetGameDataAsset().IsNull()) return RejectStartup(TEXT("Missing FOLD GameDataAsset configuration"));
	Manager->StartLoading(Assets->GetGameDataAsset(), UFOLDStatics::GetMapPackage(*GetWorld()), OptionsString,
		FSimpleDelegate::CreateUObject(this, &ThisClass::OnExperienceLoaded),
		FSimpleDelegate::CreateUObject(this, &ThisClass::CancelPendingRequests));
}

void AFOLDGameMode::OnExperienceLoaded()
{
	auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	if (!Manager || Manager->GetState() == EFOLDExperienceState::Stopped) return;
	if (!Manager->PrepareWorld([this](const UFOLDExperienceDefinition& Definition, FString& Error)
		{
			return ConfigureWorld(Definition, Error);
		}))
	{
		if (Manager->GetState() == EFOLDExperienceState::Failed) RejectStartup(Manager->GetFailureReason());
		return;
	}
	TryStartPlay();
}

void AFOLDGameMode::RejectStartup(const FString& Reason)
{
	StartupFailure = Reason;
	UE_LOG(LogFOLDWorld, Error, TEXT("Cannot prepare %s: %s"), *GetNameSafe(GetWorld()), *Reason);
	CancelPendingRequests();
	if (auto* Instance = GetGameInstance())
	{
		if (auto* Screen = Instance->GetSubsystem<ULoadingScreenManager>()) Screen->AllowRecoveryInput(GetWorld());
	}
}

void AFOLDGameMode::CancelPendingRequests()
{
	auto* Instance = GetGameInstance();
	if (!Instance || Instance->GetWorld() != GetWorld()) return;
	if (auto* Travel = Instance->GetSubsystem<ULevelTransitionSubsystem>()) Travel->CancelPending();
	if (auto* Saves = Instance->GetSubsystem<UPersistentDataSubsystem>()) Saves->ClearPending();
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

	auto* Travel = Instance->GetSubsystem<ULevelTransitionSubsystem>();
	auto* Saves = Instance->GetSubsystem<UPersistentDataSubsystem>();
	if (Saves && Saves->HasPendingLoad())
	{
		if (Travel) Travel->CancelPending();
		return Saves->CommitLoad(*World, OptionsString, OutError);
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
	if (!Presets->InitializeWorld(*World, OutError)) return false;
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
	bStartRequested = true;
	TryStartPlay();
}

void AFOLDGameMode::TryStartPlay()
{
	// Unreal and the loader can arrive in either order. Never let a callback enter StartPlay twice.
	if (!bStartRequested || bStarted || !StartupFailure.IsEmpty()) return;
	auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	if (!Manager || Manager->GetState() != EFOLDExperienceState::Prepared) return;
	bStarted = true;
	Super::StartPlay();
	// BeginPlay can initiate travel. Only announce the same, still active world.
	if (IsValid(Manager) && GetWorld() && GetWorld()->HasBegunPlay()
		&& Manager == UFOLDExperienceManagerComponent::Find(GetWorld()))
	{
		// Controllers and restored positions are available only after BeginPlay.
		auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
		const auto* Experience = Manager->GetExperience();
		if (Experience && Experience->InitialMode == EFOLDPlayMode::Combat && Modes
			&& !Modes->IsInCombat() && !Modes->SetMode(EFOLDPlayMode::Combat))
		{
			UE_LOG(LogFOLDWorld, Warning, TEXT("Cannot place player on combat grid, continuing in exploration"));
		}
		if (IsValid(Manager)) Manager->CompleteStartup();
	}
}
