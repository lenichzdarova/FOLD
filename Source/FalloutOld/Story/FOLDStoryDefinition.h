#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Rules/FOLDCondition.h"
#include "Rules/FOLDConsequence.h"
#include "FOLDStoryDefinition.generated.h"

class UFOLDCharacterInstance;
class UFOLDWorldStateSubsystem;

USTRUCT(BlueprintType)
struct FFOLDStoryChoice
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FFOLDCondition Condition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FFOLDConsequence Effect;

	// None finishes the story.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FName Next;
};

USTRUCT(BlueprintType)
struct FFOLDStoryNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	TMap<FName, FFOLDStoryChoice> Choices;

	// World changes can redirect a live objective without granting a choice or its rewards.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FName Redirect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FFOLDCondition RedirectWhen;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	bool bFailed = false;
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDStoryDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Story")
	FText Title;

	// Retained to read legacy data. New conversations use UFOLDDialogueDefinition.
	UPROPERTY()
	bool bDialogue = false;

	// Direct starts gather Sources here. Dialogue starts use the conversation's prepared parameters.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Story")
	FFOLDCondition StartCondition;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Story")
	FName Entry;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Story")
	TMap<FName, FFOLDStoryNode> Nodes;

	bool IsPlayable() const;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDStoryInstance
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Story")
	TObjectPtr<UFOLDStoryDefinition> Definition;

	UPROPERTY(BlueprintReadOnly, Category="Story")
	FName Current;

	bool IsFailed() const;
	void Refresh(const UFOLDWorldStateSubsystem& State);

	const FFOLDStoryChoice* Resolve(FName ExpectedNode, FName Choice, const UFOLDCharacterInstance* Speaker,
		const UFOLDWorldStateSubsystem& State) const;
	bool Choose(FName ExpectedNode, FName Choice, const UFOLDCharacterInstance* Speaker,
		UFOLDWorldStateSubsystem& State);
};
