#pragma once

#include "CoreMinimal.h"
#include "Rules/FOLDRules.h"
#include "FOLDCondition.generated.h"

// A configurable gate for callers that collect their own inputs at execution time.
USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDCondition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Conditions", meta=(ShowOnlyInnerProperties))
	FFOLDRules Rules;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Conditions")
	TArray<TObjectPtr<UFOLDRuleInputSource>> Sources;

	bool IsConfigured() const;

	// For simulations and transactions whose caller has already supplied all parameters.
	bool MeetsPrepared(const FFOLDRuleContext& Inputs) const { return Rules.Meets(Inputs); }
	void PostSerialize(const FArchive& Archive);

	// Original reflected names are read once when loading existing project data.
	UPROPERTY()
	FGameplayTagContainer Required;

	UPROPERTY()
	FGameplayTagContainer Forbidden;

	UPROPERTY()
	FGameplayTag Perk;

	UPROPERTY()
	FGameplayTag Skill;

	UPROPERTY()
	int32 Rank = 1;

	UPROPERTY()
	FGameplayTag Faction;

	UPROPERTY()
	int32 MinimumReputation = 0;
};

template<>
struct TStructOpsTypeTraits<FFOLDCondition> : TStructOpsTypeTraitsBase2<FFOLDCondition>
{
	enum { WithPostSerialize = true };
};
