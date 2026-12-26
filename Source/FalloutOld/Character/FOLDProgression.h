#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Rules/FOLDAttributes.h"
#include "Character/FOLDAdvancement.h"
#include "FOLDProgression.generated.h"

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDProgression
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Progression")
	FFOLDAttributes Attributes;

	UPROPERTY(BlueprintReadOnly, Category="Progression")
	FFOLDAdvancement Advancement;

	UPROPERTY(BlueprintReadOnly, Category="Progression")
	FGameplayTagContainer TaggedSkills;

	UPROPERTY(BlueprintReadOnly, Category="Progression")
	int32 Experience = 0;

	UPROPERTY(BlueprintReadOnly, Category="Progression")
	int32 SkillPoints = 0;

	// Starting ranks cost no training points and must survive later definition edits.
	UPROPERTY(BlueprintReadOnly, Category="Progression")
	TMap<FGameplayTag, int32> StartingSkills;

	UPROPERTY(BlueprintReadOnly, Category="Progression")
	TMap<FGameplayTag, int32> Skills;

	UPROPERTY(BlueprintReadOnly, Category="Progression")
	TMap<FGameplayTag, int32> PerkRanks;

	int32 Level() const { return Advancement.LevelAt(Experience); }
	int32 AvailablePerks() const;
	int32 TrainingPrice(FGameplayTag Skill) const;
	bool MigrateLegacy();
	bool IsValid() const;
	bool GainExperience(int32 Amount);
	bool Train(FGameplayTag Skill);

private:
	friend class UFOLDCharacterInstance;

	bool AddPerkRank(FGameplayTag Perk, int32 RankLimit);

	// Read only during migration of pre-v5 saves.
	UPROPERTY()
	FGameplayTagContainer Perks;
};
