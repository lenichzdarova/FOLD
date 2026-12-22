#include "Travel/LevelTransitionSubsystem.h"

#include "Core/WorldPresetSubsystem.h"
#include "Kismet/GameplayStatics.h"

void ULevelTransitionSubsystem::RequestTransitionToGameLevel(const TSoftObjectPtr<UWorld> TargetLevelAsset,
	const FGameplayTag& InPlayerSpawnTag, bool bAbsolute, FString Options)
{
	PlayerSpawnTag = InPlayerSpawnTag;
	UWorld* World = GetWorld();
	UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(World);
	UWorldPresetSubsystem* WorldPresetSubsystem = GameInstance->GetSubsystem<UWorldPresetSubsystem>();
	WorldPresetSubsystem->MakePresetFromWorld(World, false);
	UGameplayStatics::OpenLevelBySoftObjectPtr(World, TargetLevelAsset, bAbsolute, Options);
}
