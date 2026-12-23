#pragma once

#include "CoreMinimal.h"
#include "SaveGame/FOLDSaveParticipant.h"
#include "Engine/DataAsset.h"
#include "World/FOLDWorldState.h"
#include "FOLDJournal.generated.h"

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
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDStoryDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Retained to read legacy data. New conversations use UFOLDDialogueDefinition.
	UPROPERTY()
	bool bDialogue = false;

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

	bool Choose(FName ExpectedNode, FName Choice, const UFOLDCharacterInstance* Speaker,
		UFOLDWorldStateSubsystem& State);
};

UCLASS()
class FALLOUTOLD_API UFOLDJournal : public UGameInstanceSubsystem, public IFOLDSaveParticipant
{
	GENERATED_BODY()

public:
	virtual void CaptureSave(UFOLDSaveGame& Destination) const override;
	virtual bool ValidateSave(const UFOLDSaveGame& Source) const override;
	virtual void RestoreSave(const UFOLDSaveGame& Source) override;

	UFUNCTION(BlueprintCallable, Category="Story")
	bool Start(UFOLDStoryDefinition* Story);

	UFUNCTION(BlueprintCallable, Category="Story")
	bool Choose(UFOLDStoryDefinition* Story, FName ExpectedNode, FName Choice, UFOLDCharacterInstance* Speaker);

	UPROPERTY(BlueprintReadOnly, Category="Story")
	TMap<FPrimaryAssetId, FFOLDStoryInstance> Entries;
};
