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
	const TSoftObjectPtr<UFOLDGameData>& GetGameDataAsset() const { return GameDataAsset; }

	// A successful empty selection requests the native scenario. Broken overrides are errors.
	bool SelectExperience(const UFOLDGameData& Data, FName MapPackage, const FString& Options,
		TSoftObjectPtr<UFOLDExperienceDefinition>& OutExperience, FString& OutError,
		const TSoftObjectPtr<UFOLDExperienceDefinition>& WorldOverride = TSoftObjectPtr<UFOLDExperienceDefinition>()) const;

private:
	UPROPERTY(Config)
	TSoftObjectPtr<UFOLDGameData> GameDataAsset;
};
