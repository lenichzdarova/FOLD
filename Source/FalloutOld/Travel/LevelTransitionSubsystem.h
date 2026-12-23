#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LevelTransitionSubsystem.generated.h"

class UFOLDWorldMap;

UCLASS()
class FALLOUTOLD_API ULevelTransitionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Travel")
	bool Travel(UFOLDWorldMap* Map, FName Route);

	bool RequestTransitionToGameLevel(TSoftObjectPtr<UWorld> TargetLevelAsset,
		const FGameplayTag& InPlayerSpawnTag, bool bAbsolute = true, FString Options = FString(), int32 Duration = 0);
	FGameplayTag ConsumeSpawnTag(const UWorld& World);

private:
	int32 PendingMinutes = 0;
	FName DestinationPackage;
	FGameplayTag PlayerSpawnTag;
};
