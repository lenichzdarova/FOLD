#pragma once

#include "CoreMinimal.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/DataAsset.h"
#include "FOLDExperienceDefinition.generated.h"

class UFOLDAbilitySet;
class UPlayerControllerConfig;

// One scenario per world. Instances of this asset are shared and read-only at runtime.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDExperienceDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Disable in front-end worlds which must leave the campaign untouched.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="World")
	bool bUseCampaign = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="World")
	EFOLDPlayMode InitialMode = EFOLDPlayMode::Exploration;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Player")
	bool bEnablePlayerControls = true;

	// An empty override keeps the configuration assigned on the controller Blueprint.
	UPROPERTY(EditDefaultsOnly, Category="Player", meta=(EditCondition="bEnablePlayerControls"))
	TObjectPtr<UPlayerControllerConfig> ControllerConfig;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Characters")
	TArray<TObjectPtr<UFOLDAbilitySet>> CharacterAbilitySets;

	bool ValidateConfiguration(FString& OutError) const;
};
