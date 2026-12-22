#include "Travel/LevelTransitionSubsystem.h"

#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDLog.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/WorldPresetSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void ULevelTransitionSubsystem::RequestTransitionToGameLevel(TSoftObjectPtr<UWorld> TargetLevelAsset,
	const FGameplayTag& InPlayerSpawnTag, bool bAbsolute, FString Options)
{
	UWorld* World = GetWorld();
	if (!World || TargetLevelAsset.IsNull()) return;
	const auto* Manager = UFOLDExperienceManagerComponent::Find(World);
	if (Manager && !Manager->IsReady()) return;
	if (!Manager || Manager->GetExperience()->bUseCampaign)
	{
		auto* Presets = GetGameInstance()->GetSubsystem<UWorldPresetSubsystem>();
		if (!Presets || !Presets->MakePresetFromWorld(World))
		{
			UE_LOG(LogFOLDWorld, Error, TEXT("Cannot leave %s because the snapshot failed"), *World->GetName());
			return;
		}
	}
	DestinationPackage = FName(*UWorld::RemovePIEPrefix(TargetLevelAsset.ToSoftObjectPath().GetLongPackageName(), nullptr));
	PlayerSpawnTag = InPlayerSpawnTag;
	UGameplayStatics::OpenLevelBySoftObjectPtr(World, TargetLevelAsset, bAbsolute, Options);
}

FGameplayTag ULevelTransitionSubsystem::ConsumeSpawnTag(const UWorld& World)
{
	const FGameplayTag Result = DestinationPackage == UFOLDStatics::GetMapPackage(World) ? PlayerSpawnTag : FGameplayTag();
	DestinationPackage = NAME_None;
	PlayerSpawnTag = FGameplayTag();
	return Result;
}
