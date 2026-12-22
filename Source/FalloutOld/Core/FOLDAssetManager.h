#pragma once

#include "CoreMinimal.h"
#include "Engine/AssetManager.h"
#include "FOLDAssetManager.generated.h"

class UFOLDExperienceDefinition;
class UFOLDGameData;

UCLASS(Config=Game)
class FALLOUTOLD_API UFOLDAssetManager : public UAssetManager
{
	GENERATED_BODY()

public:
	// Called once during map initialization, before actors receive BeginPlay.
	const UFOLDGameData* LoadGameData(FString& OutError) const;
	const UFOLDExperienceDefinition* LoadExperience(const UFOLDGameData& Data, FName MapPackage,
		const FString& Options, FString& OutError) const;

private:
	UPROPERTY(Config)
	TSoftObjectPtr<UFOLDGameData> GameDataAsset;
};
