#pragma once

#include "CoreMinimal.h"
#include "Character/FOLDProgression.h"
#include "Entities/FOLDEntity.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "FOLDCharacterDefinition.generated.h"

class UFOLDPerkCatalog;
class UFOLDCharacterBodyFragment;
class UAnimInstance;
class UAttributeListConfig;
class USkillListConfig;

UCLASS(meta=(DisplayName="Prototype starting stats"))
class FALLOUTOLD_API UFOLDStartingStatsFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Prototype")
	TObjectPtr<UAttributeListConfig> Attributes;

	UPROPERTY(EditDefaultsOnly, Category="Prototype")
	TObjectPtr<USkillListConfig> Skills;
};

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

	// Opt in only on playable templates. Zero keeps authored SPECIAL fixed.
	UPROPERTY(EditDefaultsOnly, Category="Creation", meta=(ClampMin="0", ClampMax="70"))
	int32 CreationBudget = 0;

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
	bool BuildProgression(FFOLDProgression& OutProgression) const;
	bool BuildPlayerProgression(const FFOLDAttributes& Allocation, const FGameplayTagContainer& ChosenSkills,
		FFOLDProgression& OutProgression) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
	bool InitializeProgression(FFOLDProgression& Initial) const;
};
