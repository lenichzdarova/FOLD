#pragma once

#include "CoreMinimal.h"
#include "Dialogue/FOLDDialogueSession.h"
#include "UObject/StrongObjectPtrTemplates.h"
#include "Widgets/SCompoundWidget.h"
#include "FOLDDialoguePreview.generated.h"

class IDetailsView;
class SBox;
class STextBlock;

UCLASS()
class UFOLDDialogueProfile : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="Preview", meta=(ClampMin=1, ClampMax=100))
	int32 Roll = 50;

	UPROPERTY(EditAnywhere, Category="Preview", meta=(ShowOnlyInnerProperties))
	FFOLDRuleContext Inputs;
};

class SFOLDDialoguePreview final : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFOLDDialoguePreview) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, UFOLDDialogueDefinition* Definition);
	void Restart(FGuid From = FGuid());
	void Recompile();
	const TArray<FFOLDDialogueIssue>& GetIssues() const { return Issues; }
	FGuid CurrentNode() const { return Session.Current; }
	FGuid Continuation() const { return Session.Returns.IsEmpty() ? FGuid() : Session.Returns.Last(); }

private:
	friend class FFOLDDialogueReplayTest;
	TWeakObjectPtr<UFOLDDialogueDefinition> Asset;
	TStrongObjectPtr<UFOLDDialogueProfile> Profile;
	TSharedPtr<IDetailsView> Details;
	TSharedPtr<SBox> Monitor;
	TSharedPtr<STextBlock> Report;
	FFOLDRulePlan Plan;
	FFOLDDialogueSession Session;
	TArray<FFOLDDialogueIssue> Issues;
	TArray<FString> Diagnostics;
	FGuid StartNode;
	TArray<FGuid> Path;
	TArray<int32> Encounters;

	FReply ResetPreview();
	FReply RepeatPreview();
	bool CanRepeat() const { return Session.ID.IsValid(); }
	bool BeginPreview(FGuid From, FFOLDRuleContext Inputs);
	void Respond(FFOLDChoiceToken Token);
	void Display();
	void Stop(const FString& Reason);
};
