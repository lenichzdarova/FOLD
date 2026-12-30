#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FOLDGameData.generated.h"

class UFOLDExperienceDefinition;
class UFOLDCharacterDefinition;

// Project-wide campaign entry point and scenario bindings.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDGameData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Scenarios")
	TSoftObjectPtr<UFOLDExperienceDefinition> DefaultExperience;

	bool ValidateConfiguration(FString& OutError) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	// The menu starts a campaign here. A soft reference avoids loading a world with the menu.
	UPROPERTY(EditDefaultsOnly, Category="Scenarios")
	TSoftObjectPtr<UWorld> NewGameMap;

	UPROPERTY(EditDefaultsOnly, Category="Scenarios")
	TObjectPtr<UFOLDCharacterDefinition> NewGameHero;

	// Keys are full map package names, for example /Game/Maps/Transition.
	UPROPERTY(EditDefaultsOnly, Category="Scenarios")
	TMap<FName, TSoftObjectPtr<UFOLDExperienceDefinition>> MapExperiences;
};
