#include "Travel/LevelTransitionSubsystem.h"

#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDLog.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/Misc/FOLDParty.h"
#include "Contracts/FOLDInteractionView.h"
#include "Core/WorldPresetSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Misc/PackageName.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "Travel/FOLDWorldMap.h"
#include "World/FOLDWorldState.h"

bool FFOLDPendingTravel::Begin(FName Destination, FGameplayTag Spawn, int32 Duration)
{
	if (IsPending() || Destination.IsNone() || Duration < 0) return false;
	Package = Destination;
	SpawnTag = Spawn;
	Minutes = Duration;
	return true;
}

bool FFOLDPendingTravel::Commit(FName ArrivedAt, UFOLDWorldStateSubsystem* Simulation, FGameplayTag& OutSpawn)
{
	OutSpawn = FGameplayTag();
	const FFOLDPendingTravel Request = *this;
	Cancel();
	if (!Request.IsPending() || Request.Package != ArrivedAt) return true;
	if (Request.Minutes > 0 && (!Simulation || !Simulation->Advance(Request.Minutes))) return false;
	OutSpawn = Request.SpawnTag;
	return true;
}

bool ULevelTransitionSubsystem::Travel(UFOLDWorldMap* Map, FName Route)
{
	const auto* Path = IsValid(Map) ? Map->Routes.Find(Route) : nullptr;
	auto* World = GetWorld();
	const auto* State = GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>();
	if (HasPendingTravel() || !World || !Path || !State || Path->Minutes <= 0 || State->GetMinutes() > MAX_int64 - Path->Minutes)
		return false;
	TSoftObjectPtr<UWorld> Destination;
	FGameplayTag Arrival;
	if (!Path->PickDestination(UFOLDStatics::GetMapPackage(*World), FMath::RandRange(1, 100), Destination, Arrival))
		return false;
	return TravelTo(Destination, Arrival, Path->Minutes);
}

bool ULevelTransitionSubsystem::TravelTo(TSoftObjectPtr<UWorld> TargetLevelAsset, FGameplayTag Arrival, int32 Duration)
{
	auto* World = GetWorld();
	const auto* Party = UFOLDStatics::GetPlayerParty(World);
	if (!Party || Party->GetOrder().Groups.Num() < 2) return Depart(TargetLevelAsset,Arrival,Duration);
	const auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>();
	auto* View = IFOLDInteractionView::Find(World);
	if (!View || !Modes || Modes->IsInCombat() || Modes->IsChangingMode() || HasPendingTravel()
		|| Duration < 0 || TargetLevelAsset.IsNull() || UFOLDDialogueSubsystem::IsTalking(World)
		|| !FPackageName::DoesPackageExist(UFOLDStatics::GetMapPackage(TargetLevelAsset).ToString())) return false;
	return View->ConfirmGroupTravel([Weak=TWeakObjectPtr<ULevelTransitionSubsystem>(this),
		Source=TWeakObjectPtr<UWorld>(World),Revision=Party->GetRevision(),TargetLevelAsset,Arrival,Duration]
	{
		auto* System = Weak.Get();
		const auto* Current = UFOLDStatics::GetPlayerParty(Source.Get());
		if (System && Current && System->GetWorld() == Source.Get() && Current->GetRevision() == Revision)
			System->Depart(TargetLevelAsset,Arrival,Duration);
	});
}

bool ULevelTransitionSubsystem::Depart(TSoftObjectPtr<UWorld> TargetLevelAsset, FGameplayTag Arrival, int32 Duration)
{
	UWorld* World = GetWorld();
	if (!World || !GEngine || HasPendingTravel() || UFOLDDialogueSubsystem::IsTalking(World) || Duration < 0) return false;
	const FName Destination = UFOLDStatics::GetMapPackage(TargetLevelAsset);
	if (Destination.IsNone() || !FPackageName::DoesPackageExist(Destination.ToString()))
	{
		UE_LOG(LogFOLDWorld, Warning, TEXT("Cannot travel to %s: missing map package %s"),
			*TargetLevelAsset.ToString(), *Destination.ToString());
		return false;
	}
	const auto* Saves = GetGameInstance()->GetSubsystem<UPersistentDataSubsystem>();
	const auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>();
	if ((Saves && Saves->IsBusy()) || (Modes && (Modes->IsInCombat() || Modes->IsApplyingMode()))) return false;
	const auto* Manager = UFOLDExperienceManagerComponent::Find(World);
	if (Manager && !Manager->IsReady()) return false;
	// Snapshot hooks can trigger another travel or save. Reserve the request first.
	if (!Pending.Begin(Destination, Arrival, Duration)) return false;
	if (!Manager || Manager->GetExperience()->bUseCampaign)
	{
		auto* Presets = GetGameInstance()->GetSubsystem<UWorldPresetSubsystem>();
		if (!Presets || !Presets->MakePresetFromWorld(World))
		{
			CancelPending();
			UE_LOG(LogFOLDWorld, Error, TEXT("Cannot leave %s because the snapshot failed"), *World->GetName());
			return false;
		}
	}
	GEngine->OnTravelFailure().AddUObject(this, &ThisClass::TravelFailed);
	UE_LOG(LogFOLDWorld, Log, TEXT("Travel from %s to %s (requested %s)"),
		*World->GetName(), *Destination.ToString(), *TargetLevelAsset.ToString());
	UGameplayStatics::OpenLevel(World, Destination, true);
	return HasPendingTravel();
}

bool ULevelTransitionSubsystem::CommitArrival(const UWorld& World, FGameplayTag& OutSpawn)
{
	if (GEngine) GEngine->OnTravelFailure().RemoveAll(this);
	return Pending.Commit(UFOLDStatics::GetMapPackage(World),
		GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>(), OutSpawn);
}

void ULevelTransitionSubsystem::CancelPending()
{
	if (GEngine) GEngine->OnTravelFailure().RemoveAll(this);
	Pending.Cancel();
}

void ULevelTransitionSubsystem::TravelFailed(UWorld* World, ETravelFailure::Type Failure, const FString& Reason)
{
	if (!World || World->GetGameInstance() == GetGameInstance()) CancelPending();
}

void ULevelTransitionSubsystem::Deinitialize()
{
	CancelPending();
	Super::Deinitialize();
}
