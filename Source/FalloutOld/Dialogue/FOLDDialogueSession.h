#pragma once

#include "CoreMinimal.h"
#include "Dialogue/FOLDDialogueDefinition.h"

// A response belongs to a specific visit. Returning to the same node invalidates old input.
struct FALLOUTOLD_API FFOLDChoiceToken
{
	FGuid Session;
	int32 Step = 0;
	FGuid Reply;
};

struct FALLOUTOLD_API FFOLDResponse
{
	FFOLDChoiceToken Token;
	FText Text;
	FText Reason;
	bool bEnabled = false;
	bool bPreviouslyChosen = false;
	bool bOpensTrade = false;
};

struct FALLOUTOLD_API FFOLDConversationView
{
	FText Speaker;
	FText Line;
	FText Notice;
	int32 Step = 0;
	TArray<FFOLDResponse> Responses;
	TArray<FString> Diagnostics;
	bool HasEnabledResponse() const
	{
		return Responses.ContainsByPredicate([](const FFOLDResponse& Row) { return Row.bEnabled; });
	}
};

struct FALLOUTOLD_API FFOLDDialogueSession
{
	FGuid ID;
	FGuid Current;
	int32 Step = 0;
	TArray<FGuid> Returns;
	EFOLDDialogueExit Exit = EFOLDDialogueExit::Leave;
	bool bFinished = false;
	TArray<FString> TransitionTrace;

	bool Start(const UFOLDDialogueDefinition& Definition, FFOLDRulePlan& Plan, int32 ForcedRoll = 0,
		FGuid StartAt = FGuid());
	bool Choose(const UFOLDDialogueDefinition& Definition, const FFOLDChoiceToken& Token,
		FFOLDRulePlan& Plan, int32 ForcedRoll = 0);
	FFOLDConversationView Describe(const UFOLDDialogueDefinition& Definition,
		const FFOLDRuleContext& Context, bool bDebug = false) const;

private:
	bool Advance(const UFOLDDialogueDefinition& Definition, FFOLDRulePlan& Plan, int32 ForcedRoll);
};
