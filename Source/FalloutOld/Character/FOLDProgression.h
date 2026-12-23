#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Rules/FOLDAttributes.h"
#include "FOLDProgression.generated.h"

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDProgression
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Progression")
	FFOLDAttributes Attributes;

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
	FGameplayTagContainer Perks;

	int32 Level() const;
	bool IsValid() const;
	bool GainExperience(int32 Amount);
	bool Train(FGameplayTag Skill);
	bool LearnPerk(FGameplayTag Perk);
};
