#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "SaveGame/FOLDGameplayActorData.h"

class UFOLDActorsDataStorage;
class UFOLDActorRefSubsystem;
class UFOLDIdentityComponent;
struct FWorldPreset;

// One synchronous operation before BeginPlay. The input snapshot stays immutable
// even when construction scripts or Serialize call back into game code.
class FFOLDWorldRestore
{
public:
	static bool Apply(UWorld& InWorld, const FWorldPreset* Preset, const TSet<FGuid>& Travellers,
		const UFOLDActorsDataStorage& Storage, FString& OutError);

private:
	struct FEntry
	{
		FGuid ID;
		TWeakObjectPtr<AActor> Actor;
		TOptional<FFOLDGameplayActorData> Saved;
		FTransform OriginalTransform = FTransform::Identity;
		bool bSpawning = false;
		bool bCaptured = false;
	};

	struct FWrite
	{
		TWeakObjectPtr<UObject> Target;
		const TArray<uint8>* Source = nullptr;
		TArray<uint8> Original;
		bool bApplied = false;
	};

	explicit FFOLDWorldRestore(UWorld& InWorld) : World(InWorld) {}

	bool Plan(const FWorldPreset* Preset, const TSet<FGuid>& Travellers, const UFOLDActorsDataStorage& Storage);
	bool Prepare(FEntry& Entry);
	bool Spawn(FEntry& Entry);
	bool QueueWrite(UObject* Target, const TArray<uint8>& Bytes, bool bExisting);
	bool Restore();
	bool CollectRoles();
	bool RetireObsolete();
	void Commit(UFOLDActorRefSubsystem& Registry);
	bool Rollback();

	UWorld& World;
	TArray<FEntry> Entries;
	TArray<FWrite> Writes;
	TArray<TWeakObjectPtr<UActorComponent>> AddedComponents;
	TArray<TWeakObjectPtr<AActor>> Obsolete;
	TMap<FGameplayTag, TWeakObjectPtr<UFOLDIdentityComponent>> Roles;
	FString Error;
};
