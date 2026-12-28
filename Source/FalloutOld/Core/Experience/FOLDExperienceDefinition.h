#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Contracts/FOLDPlayMode.h"
#include "Engine/DataAsset.h"
#include "FOLDExperienceDefinition.generated.h"

class UFOLDAbilitySet;
class UFOLDEncounterRoster;
class UFOLDCharacterDefinition;
class UFOLDHUDLayout;
class UFOLDMenuScreen;
class UPlayerControllerConfig;
class UUserWidget;

UENUM(BlueprintType)
enum class EFOLDHUDContext : uint8
{
	Always,
	Exploration,
	Combat
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDHUDWidget
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="UI", meta=(Categories="UI.Extension.HUD"))
	FGameplayTag Point;

	UPROPERTY(EditAnywhere, Category="UI")
	TSubclassOf<UUserWidget> Widget;

	UPROPERTY(EditAnywhere, Category="UI")
	EFOLDHUDContext Context = EFOLDHUDContext::Always;

	bool Matches(EFOLDPlayMode Mode) const;
};

// One scenario per world. Instances of this asset are shared and read-only at runtime.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDExperienceDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Registered Game Features plugin names in activation order. No URLs or file paths.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Game Features")
	TArray<FString> GameFeaturesToEnable;

	// Loaded after feature activation, retained while this experience is active.
	UPROPERTY(EditDefaultsOnly, Category="Loading", meta=(AssetBundles="FOLD"))
	TArray<TSoftObjectPtr<UObject>> RequiredAssets;

	// Disable in front-end worlds which must leave the campaign untouched.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="World")
	bool bUseCampaign = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="World")
	EFOLDPlayMode InitialMode = EFOLDPlayMode::Exploration;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Player")
	bool bEnablePlayerControls = false;

	// Required for playable experiences. Front-end maps use CommonUI input.
	UPROPERTY(EditDefaultsOnly, Category="Player", meta=(EditCondition="bEnablePlayerControls"))
	TObjectPtr<UPlayerControllerConfig> ControllerConfig;

	// Used only for a new player without a template on the placed character.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Characters")
	TObjectPtr<UFOLDCharacterDefinition> DefaultPlayerDefinition;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Characters")
	TArray<TObjectPtr<UFOLDAbilitySet>> CharacterAbilitySets;

	UPROPERTY(EditDefaultsOnly, Category="Characters")
	bool bEnableCombatCommands = true;

	// Dialogue exits can supply a more specific policy for a scripted encounter.
	UPROPERTY(EditDefaultsOnly, Category="Combat")
	TObjectPtr<UFOLDEncounterRoster> EncounterRoster;

	UPROPERTY(EditDefaultsOnly, Category="UI")
	bool bShowCharacterConsole = true;

	// Empty selects the built-in point-and-click layout.
	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<UFOLDHUDLayout> HUDLayout;

	UPROPERTY(EditDefaultsOnly, Category="UI", meta=(TitleProperty="Point"))
	TArray<FFOLDHUDWidget> HUDWidgets;

	UPROPERTY(EditDefaultsOnly, Category="UI")
	TSubclassOf<UFOLDMenuScreen> InitialMenu;

	bool ValidateConfiguration(FString& OutError) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
