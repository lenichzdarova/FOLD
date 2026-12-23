#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "FOLDProgression.generated.h"

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDAttributes
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Strength = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Perception = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Endurance = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Charisma = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Intelligence = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Agility = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Luck = 5;

	bool IsValid() const;
	int32 Initiative() const { return 2 * Perception + Agility; }
	int32 HitPoints() const { return 15 + Strength + 2 * Endurance; }
	int32 ActionPoints() const { return 6 + Agility / 2; }
};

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
