#pragma once

#include "CoreMinimal.h"
#include "Rules/FOLDRules.h"
#include "Rules/FOLDConsequence.h"
#include "FOLDRuleChanges.generated.h"

UENUM()
enum class EFOLDChange : uint8
{
	SetFact, ClearFact, Remember, Forget, SetLocal, ClearLocal, Reputation, GiveItem, TakeItem,
	Experience, StartQuest, SetStage, CompleteQuest, Recruit, Dismiss, Schedule
};

USTRUCT()
struct FALLOUTOLD_API FFOLDRuleChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Effect")
	EFOLDChange Kind = EFOLDChange::SetFact;

	UPROPERTY(EditAnywhere, Category="Effect", meta=(EditCondition="Kind == EFOLDChange::SetFact || Kind == EFOLDChange::ClearFact || Kind == EFOLDChange::Remember || Kind == EFOLDChange::Forget || Kind == EFOLDChange::SetLocal || Kind == EFOLDChange::ClearLocal || Kind == EFOLDChange::Reputation", EditConditionHides))
	FGameplayTag Tag;

	UPROPERTY(EditAnywhere, Category="Effect", meta=(EditCondition="Kind == EFOLDChange::TakeItem || Kind == EFOLDChange::GiveItem", EditConditionHides))
	TObjectPtr<UFOLDItemDefinition> Item;

	UPROPERTY(EditAnywhere, Category="Effect", meta=(EditCondition="Kind == EFOLDChange::TakeItem || Kind == EFOLDChange::GiveItem || Kind == EFOLDChange::Experience || Kind == EFOLDChange::Reputation || Kind == EFOLDChange::Schedule", EditConditionHides))
	int32 Amount = 1;

	UPROPERTY(EditAnywhere, Category="Effect", meta=(EditCondition="Kind == EFOLDChange::StartQuest || Kind == EFOLDChange::SetStage || Kind == EFOLDChange::CompleteQuest", EditConditionHides))
	TObjectPtr<UFOLDStoryDefinition> Quest;

	UPROPERTY(EditAnywhere, Category="Effect", meta=(EditCondition="Kind == EFOLDChange::SetStage", EditConditionHides))
	FName Stage;

	UPROPERTY(EditAnywhere, Category="Effect", meta=(EditCondition="Kind == EFOLDChange::Schedule", EditConditionHides))
	FFOLDConsequence Delayed;

	bool IsConfigured() const;
};

USTRUCT()
struct FALLOUTOLD_API FFOLDChanges
{
	GENERATED_BODY()

	// An optional stable reward key shared by all paths to the same reward.
	UPROPERTY(EditAnywhere, Category="Effects")
	FGameplayTag OncePerCampaign;

	UPROPERTY(EditAnywhere, Category="Effects", meta=(TitleProperty="Kind"))
	TArray<FFOLDRuleChange> Actions;

	bool IsConfigured() const;
};

struct FALLOUTOLD_API FFOLDRulePlan
{
	FFOLDRuleContext State;
	TArray<FFOLDRuleChange> Scheduled;

	bool Apply(const FFOLDChanges& Changes);

private:
	bool ApplyOne(const FFOLDRuleChange& Action);
};
