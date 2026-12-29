#pragma once

#include "CoreMinimal.h"
#include "Entities/FOLDEntity.h"
#include "Rules/FOLDRuleChanges.h"
#include "FOLDDialogueDefinition.generated.h"

class UTexture2D;
class UFOLDEncounterRoster;

namespace FOLDDialogue
{
	inline constexpr int32 MaxCallDepth = 16;
	inline constexpr int32 MaxTransitionNodes = 128;
}

UENUM()
enum class EFOLDDialogueKind : uint8
{
	Speech, Branch, Check, Effect, Call, Return, End
};

UENUM()
enum class EFOLDDialogueExit : uint8 { Leave, Combat, Trade };

UENUM()
enum class EFOLDReplyRepeat : uint8 { Allow, Hide, Disable };

USTRUCT()
struct FALLOUTOLD_API FFOLDReply
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid ID;

	UPROPERTY()
	FGuid Next;

	UPROPERTY(EditAnywhere, Category="Reply", meta=(MultiLine=true))
	FText Text;

	// The history is shared by the party, scoped to this NPC and dialogue asset.
	UPROPERTY(EditAnywhere, Category="Reply")
	EFOLDReplyRepeat Repeat = EFOLDReplyRepeat::Allow;

	UPROPERTY(EditAnywhere, Category="Reply")
	FFOLDRules Visible;

	UPROPERTY(EditAnywhere, Category="Reply")
	FFOLDRules Available;

	UPROPERTY(EditAnywhere, Category="Reply", meta=(MultiLine=true))
	FText LockedReason;

	UPROPERTY(EditAnywhere, Category="Reply")
	FFOLDChanges Effects;
};

USTRUCT()
struct FALLOUTOLD_API FFOLDDialogueNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Node")
	EFOLDDialogueKind Kind = EFOLDDialogueKind::Speech;

	UPROPERTY(EditAnywhere, Category="Node", meta=(EditCondition="Kind == EFOLDDialogueKind::Speech", EditConditionHides))
	FText Speaker;

	UPROPERTY(EditAnywhere, Category="Node", meta=(EditCondition="Kind == EFOLDDialogueKind::Speech", EditConditionHides, MultiLine=true))
	FText Text;

	UPROPERTY(EditAnywhere, Category="Node", meta=(EditCondition="Kind == EFOLDDialogueKind::Speech", EditConditionHides, TitleProperty="Text"))
	TArray<FFOLDReply> Replies;

	UPROPERTY(EditAnywhere, Category="Node", meta=(EditCondition="Kind == EFOLDDialogueKind::Branch", EditConditionHides))
	FFOLDRules Condition;

	UPROPERTY(EditAnywhere, Category="Node", meta=(EditCondition="Kind == EFOLDDialogueKind::Check", EditConditionHides))
	FFOLDValueSource Chance;

	UPROPERTY(EditAnywhere, Category="Node", meta=(EditCondition="Kind == EFOLDDialogueKind::Check", EditConditionHides, ClampMin="-100", ClampMax="100"))
	int32 Difficulty = 0;

	UPROPERTY(EditAnywhere, Category="Node", meta=(EditCondition="Kind == EFOLDDialogueKind::Effect", EditConditionHides))
	FFOLDChanges Effects;

	UPROPERTY(EditAnywhere, Category="Node", meta=(EditCondition="Kind == EFOLDDialogueKind::End", EditConditionHides))
	EFOLDDialogueExit Exit = EFOLDDialogueExit::Leave;

	// An empty roster uses the two speakers.
	UPROPERTY(EditAnywhere, Category="Node", meta=(EditCondition="Kind == EFOLDDialogueKind::End && Exit == EFOLDDialogueExit::Combat", EditConditionHides))
	TObjectPtr<UFOLDEncounterRoster> Roster;

	UPROPERTY()
	FGuid Next;

	UPROPERTY()
	FGuid Alternate;

	TArray<FGuid> Destinations() const;
};

struct FFOLDDialogueIssue
{
	FGuid Node;
	FString Message;
	bool bWarning = false;
	FGuid Reply = FGuid();
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDDialogueDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FGuid Entry;

	UPROPERTY()
	TMap<FGuid, FFOLDDialogueNode> Nodes;

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	TObjectPtr<UTexture2D> Portrait;

#if WITH_EDITORONLY_DATA
	// The editor module owns the graph class. Cooked builds only need the program above.
	UPROPERTY()
	TObjectPtr<UObject> EditorGraph;
#endif

	TArray<FFOLDDialogueIssue> CollectIssues() const;
	bool Validate(TArray<FString>& Errors, TArray<FString>& Warnings) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
	void ValidateFlow(TArray<FFOLDDialogueIssue>& Issues) const;
};

USTRUCT()
struct FFOLDDialogueOffer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Offer")
	TObjectPtr<UFOLDDialogueDefinition> Dialogue;

	UPROPERTY(EditAnywhere, Category="Offer")
	FFOLDRules Condition;
};

UCLASS(meta=(DisplayName="Dialogue"))
class FALLOUTOLD_API UFOLDDialogueFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Dialogue")
	TArray<TObjectPtr<UFOLDRuleInputSource>> Sources;

	// Ordered. The first matching conversation wins.
	UPROPERTY(EditDefaultsOnly, Category="Dialogue", meta=(TitleProperty="Dialogue"))
	TArray<FFOLDDialogueOffer> Offers;
};
