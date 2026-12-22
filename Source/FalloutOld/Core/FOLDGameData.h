#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FOLDGameData.generated.h"

class UGameplayAbility;
class UFOLDExperienceDefinition;

// Project-wide defaults. The native defaults also cover maps without authored data.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDGameData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UFOLDGameData();

	UPROPERTY(EditDefaultsOnly, Category="Scenarios")
	TSoftObjectPtr<UFOLDExperienceDefinition> DefaultExperience;

	// Keys are full map package names, for example /Game/Maps/TestVillage.
	UPROPERTY(EditDefaultsOnly, Category="Scenarios")
	TMap<FName, TSoftObjectPtr<UFOLDExperienceDefinition>> MapExperiences;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Characters")
	TArray<TSubclassOf<UGameplayAbility>> DefaultCharacterAbilities;
};
