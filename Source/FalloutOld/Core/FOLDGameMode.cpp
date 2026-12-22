#include "Core/FOLDGameMode.h"
#include "Core/FOLDLog.h"

#include "Core/FOLDActorRefSubsystem.h"
#include "Travel/LevelTransitionSubsystem.h"
#include "Containers/UnrealString.h"
#include "Core/WorldPresetSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Travel/PlayerSpawnZone.h"

AFOLDGameMode::AFOLDGameMode()
{
	bUseSeamlessTravel = true;
}

void AFOLDGameMode::InitGame(const FString &MapName, const FString &Options, FString &ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	ConfigureLevelAfterLoad();
}

void AFOLDGameMode::ConfigureLevelAfterLoad()
{
	auto *PresetSubsystem = GetGameInstance()->GetSubsystem<UWorldPresetSubsystem>();
	if (!PresetSubsystem) return;
	PresetSubsystem->InitializeWorld(GetWorld());
	HandlePlayerPartySpawn();
}

void AFOLDGameMode::HandlePlayerPartySpawn()
{
	const FGameplayTag SpawnZoneTag = GetPlayerSpawnTag();

	if (SpawnZoneTag.IsValid())
	{
		UWorld* World = GetWorld();

		UFOLDActorRefSubsystem* RefSubsystem = World->GetSubsystem<UFOLDActorRefSubsystem>();
		AActor* Actor = RefSubsystem ? RefSubsystem->GetActorByTag(SpawnZoneTag) : nullptr;
		APlayerSpawnZone* SpawnZone = Cast<APlayerSpawnZone>(Actor);
		if (!IsValid(SpawnZone))
		{
			UE_LOG(LogFOLDWorld, Error, TEXT("Missing player spawn zone %s in %s"), *SpawnZoneTag.ToString(), *World->GetName());
			return;
		}
		SpawnZone->MovePlayerActorsToSpawnZone();
	}
}

FGameplayTag AFOLDGameMode::GetPlayerSpawnTag() const
{
	auto GameInstance = GetGameInstance();
	auto LevelTransitionSubsystem = GameInstance->GetSubsystem<ULevelTransitionSubsystem>();
	return LevelTransitionSubsystem ? LevelTransitionSubsystem->GetSpawnTag() : FGameplayTag();
}
