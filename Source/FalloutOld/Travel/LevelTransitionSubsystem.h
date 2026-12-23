#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LevelTransitionSubsystem.generated.h"

class UFOLDWorldMap;
class UFOLDWorldStateSubsystem;

// A route belongs to one transition. Cancellation and mismatched arrivals discard it.
struct FFOLDPendingTravel
{
	bool Begin(FName Destination, FGameplayTag Spawn, int32 Duration);
	bool IsPending() const { return !Package.IsNone(); }
	bool Commit(FName ArrivedAt, UFOLDWorldStateSubsystem* Simulation, FGameplayTag& OutSpawn);
	void Cancel() { *this = {}; }

private:
	FName Package;
	FGameplayTag SpawnTag;
	int32 Minutes = 0;
};

UCLASS()
class FALLOUTOLD_API ULevelTransitionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Travel")
	bool Travel(UFOLDWorldMap* Map, FName Route);

	bool RequestTransitionToGameLevel(TSoftObjectPtr<UWorld> TargetLevelAsset,
		const FGameplayTag& InPlayerSpawnTag, bool bAbsolute = true, FString Options = FString(), int32 Duration = 0);
	bool HasPendingTravel() const { return Pending.IsPending(); }
	virtual void Deinitialize() override;

private:
	friend class AFOLDGameMode;
	bool CommitArrival(const UWorld& World, FGameplayTag& OutSpawn);
	void CancelPending();
	void TravelFailed(UWorld* World, ETravelFailure::Type Failure, const FString& Reason);

	FFOLDPendingTravel Pending;
};
