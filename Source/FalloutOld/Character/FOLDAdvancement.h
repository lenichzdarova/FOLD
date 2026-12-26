#pragma once

#include "CoreMinimal.h"
#include "FOLDAdvancement.generated.h"

// A value snapshot shared by the save, live progression and rule simulations.
USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDAdvancement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Experience", meta=(ClampMin="1"))
	int32 ExperienceStep = 1000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Experience", meta=(ClampMin="2", ClampMax="1000"))
	int32 LevelCap = 99;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Experience", meta=(ClampMin="1"))
	int32 PerkInterval = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Experience", meta=(ClampMin="0"))
	int32 BaseSkillPoints = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Experience", meta=(ClampMin="0"))
	int32 PointsPerIntelligence = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Experience", meta=(ClampMin="0"))
	int32 BaseHealthGain = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Experience", meta=(ClampMin="1"))
	int32 EnduranceDivisor = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skills", meta=(ClampMin="0"))
	int32 TaggedBonus = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skills", meta=(ClampMin="0"))
	int32 MaxTaggedSkills = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skills", meta=(ClampMin="1"))
	int32 TaggedIncrement = 2;

	// Exclusive upper bounds for the current rank. The array index + 1 is the price.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Skills")
	TArray<int32> SkillCostLimits = {100, 125, 150, 175, 200, 300};

	bool IsValid() const;
	int64 Threshold(int32 Level) const;
	int32 LevelAt(int32 Experience) const;
	int32 PointsPerLevel(int32 Intelligence) const;
	int32 HealthPerLevel(int32 Endurance) const;
	int32 SkillCap() const { return SkillCostLimits.IsEmpty() ? 0 : SkillCostLimits.Last(); }
	int32 TrainingPrice(int32 Rank) const;
	// Requires valid rules. INDEX_NONE means the final rank cannot result from training.
	int32 TrainingCost(int32 Start, int32 Final, bool bTagged) const;
};
