#pragma once

#include "CoreMinimal.h"
#include "Contracts/FOLDSaveParticipant.h"
#include "Story/FOLDStoryDefinition.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FOLDJournal.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDJournal : public UGameInstanceSubsystem, public IFOLDSaveParticipant
{
	GENERATED_BODY()

public:
	virtual void CaptureSave(UFOLDSaveGame& Destination) const override;
	virtual bool ValidateSave(const UFOLDSaveGame& Source) const override;
	virtual void RestoreSave(const UFOLDSaveGame& Source) override;

	UFUNCTION(BlueprintCallable, Category="Story")
	bool Start(UFOLDStoryDefinition* Story, UFOLDCharacterInstance* Speaker = nullptr);

	UFUNCTION(BlueprintPure, Category="Story")
	bool CanStart(UFOLDStoryDefinition* Story, UFOLDCharacterInstance* Speaker = nullptr) const;

	UFUNCTION(BlueprintPure, Category="Story")
	bool CanChoose(UFOLDStoryDefinition* Story, FName ExpectedNode, FName Choice, UFOLDCharacterInstance* Speaker) const;

	UFUNCTION(BlueprintCallable, Category="Story")
	bool Choose(UFOLDStoryDefinition* Story, FName ExpectedNode, FName Choice, UFOLDCharacterInstance* Speaker);

	void RefreshObjectives(const UFOLDWorldStateSubsystem& State);

	UPROPERTY(BlueprintReadOnly, Category="Story")
	TMap<FPrimaryAssetId, FFOLDStoryInstance> Entries;
};
