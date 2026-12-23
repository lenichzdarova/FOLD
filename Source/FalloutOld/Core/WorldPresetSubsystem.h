#pragma once

#include "CoreMinimal.h"
#include "SaveGame/WorldPreset.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "WorldPresetSubsystem.generated.h"

UCLASS()
class FALLOUTOLD_API UWorldPresetSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	friend class UPersistentDataSubsystem;

public:
	bool InitializeWorld(UWorld& World, FString& OutError);
	bool MakePresetFromWorld(UWorld* World, bool bWritePlayerPartyToPreset = false);

private:
	UPROPERTY()
	TMap<FName, FWorldPreset> Presets;

	// Actors moving with the party, excluded from the location being left.
	UPROPERTY()
	TSet<FGuid> GlobalID;

	bool bProcessing = false;
};
