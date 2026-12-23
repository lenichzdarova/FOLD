#include "Travel/LevelTransitionSubsystem.h"

#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDLog.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/WorldPresetSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Misc/PackageName.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "Travel/FOLDWorldMap.h"
#include "World/FOLDWorldState.h"

bool ULevelTransitionSubsystem::Travel(UFOLDWorldMap* Map, FName Route)
{
	const auto* Path = IsValid(Map) ? Map->Routes.Find(Route) : nullptr;
	auto* World = GetWorld();
	const auto* State = GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>();
	if (!World || !Path || !State || Path->Minutes <= 0 || State->GetMinutes() > MAX_int64 - Path->Minutes)
		return false;
	TSoftObjectPtr<UWorld> Destination;
	FGameplayTag Arrival;
	if (!Path->PickDestination(UFOLDStatics::GetMapPackage(*World), FMath::RandRange(1, 100), Destination, Arrival))
		return false;
	return RequestTransitionToGameLevel(Destination, Arrival, true, FString(), Path->Minutes);
}

bool ULevelTransitionSubsystem::RequestTransitionToGameLevel(TSoftObjectPtr<UWorld> TargetLevelAsset,
	const FGameplayTag& InPlayerSpawnTag, bool bAbsolute, FString Options, int32 Duration)
{
	UWorld* World = GetWorld();
	if (!World || UFOLDDialogueSubsystem::IsTalking(World) || TargetLevelAsset.IsNull() || Duration < 0
		|| !FPackageName::DoesPackageExist(TargetLevelAsset.ToSoftObjectPath().GetLongPackageName())) return false;
	const auto* Saves = GetGameInstance()->GetSubsystem<UPersistentDataSubsystem>();
	const auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>();
	if ((Saves && Saves->HasPendingLoad()) || (Modes && Modes->IsInCombat())) return false;
	const auto* Manager = UFOLDExperienceManagerComponent::Find(World);
	if (Manager && !Manager->IsReady()) return false;
	if (!Manager || Manager->GetExperience()->bUseCampaign)
	{
		auto* Presets = GetGameInstance()->GetSubsystem<UWorldPresetSubsystem>();
		if (!Presets || !Presets->MakePresetFromWorld(World))
		{
			UE_LOG(LogFOLDWorld, Error, TEXT("Cannot leave %s because the snapshot failed"), *World->GetName());
			return false;
		}
	}
	DestinationPackage = FName(*UWorld::RemovePIEPrefix(TargetLevelAsset.ToSoftObjectPath().GetLongPackageName(), nullptr));
	PlayerSpawnTag = InPlayerSpawnTag;
	PendingMinutes = Duration;
	UGameplayStatics::OpenLevelBySoftObjectPtr(World, TargetLevelAsset, bAbsolute, Options);
	return true;
}

FGameplayTag ULevelTransitionSubsystem::ConsumeSpawnTag(const UWorld& World)
{
	const auto* Saves = GetGameInstance()->GetSubsystem<UPersistentDataSubsystem>();
	const bool bArrived = DestinationPackage == UFOLDStatics::GetMapPackage(World) && !(Saves && Saves->HasPendingLoad());
	const FGameplayTag Result = bArrived ? PlayerSpawnTag : FGameplayTag();
	if (bArrived && PendingMinutes > 0)
	{
		if (auto* State = GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>()) State->Advance(PendingMinutes);
	}
	PendingMinutes = 0;
	DestinationPackage = NAME_None;
	PlayerSpawnTag = FGameplayTag();
	return Result;
}
