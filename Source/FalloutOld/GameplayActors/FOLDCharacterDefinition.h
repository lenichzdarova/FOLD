#pragma once

#include "CoreMinimal.h"
#include "Character/FOLDCharacterIdentity.h"
#include "Character/FOLDProgression.h"
#include "Entities/FOLDEntity.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "FOLDCharacterDefinition.generated.h"

class UFOLDAppearanceCatalog;
class UFOLDPerkCatalog;
class UFOLDCharacterBodyFragment;
class UAnimInstance;

UCLASS(Blueprintable, BlueprintType)
class FALLOUTOLD_API UFOLDCharacterDefinition : public UFOLDEntityDefinition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TSoftObjectPtr<UTexture2D> Portrait;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TSubclassOf<UAnimInstance> Animation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	FText Name;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character", meta=(ClampMin="1"))
	int32 InitialHealth = 30;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character", meta=(ClampMin="0"))
	int32 InitialActionPoints = 7;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TArray<TObjectPtr<UFOLDAbilitySet>> AbilitySets;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	FFOLDAttributes Attributes;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	bool bDeriveResources = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	int32 Age = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	FName Gender;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	FFOLDCharacterAppearance Appearance;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDAppearanceCatalog> Looks;

	// Opt in on playable templates. Scenario loadout and faction stay on the definition.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Creation")
	TObjectPtr<UFOLDPlayerDefaults> Creation;

	int32 CreationBudget() const { return Creation ? Creation->Budget : 0; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character", meta=(Categories="Character.Skills"))
	FGameplayTagContainer TaggedSkills;

	// Final starting ranks for exceptional NPCs, including any tagged skill bonus.
	UPROPERTY(EditDefaultsOnly, Category="Character", meta=(Categories="Character.Skills"))
	TMap<FGameplayTag, int32> StartingRanks;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDPerkCatalog> PerkCatalog;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	FGameplayTag Faction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	FGameplayTagContainer Traits;

	const UFOLDCharacterBodyFragment* GetBody() const;
	bool BuildProgression(FFOLDProgression& OutProgression, const FFOLDCharacterDraft* Overrides = nullptr) const;
	FFOLDCharacterDraft NewDraft() const;
	FString CheckDraft(const FFOLDCharacterDraft& Draft, FFOLDProgression& OutProgression, bool bFinal = true) const;
	bool BuildPlayerProgression(const FFOLDCharacterDraft& Draft, FFOLDProgression& OutProgression) const
	{
		return CheckDraft(Draft, OutProgression).IsEmpty();
	}

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
	bool InitializeProgression(FFOLDProgression& Initial) const;
};
