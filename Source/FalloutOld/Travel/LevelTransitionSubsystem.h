#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LevelTransitionSubsystem.generated.h"

UCLASS()
class FALLOUTOLD_API ULevelTransitionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	void RequestTransitionToGameLevel(TSoftObjectPtr<UWorld> TargetLevelAsset,
		const FGameplayTag& InPlayerSpawnTag, bool bAbsolute = true, FString Options = FString());
	FGameplayTag ConsumeSpawnTag(const UWorld& World);

private:
	FName DestinationPackage;
	FGameplayTag PlayerSpawnTag;
};
