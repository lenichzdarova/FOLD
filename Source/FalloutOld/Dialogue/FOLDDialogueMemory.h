#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Dialogue/FOLDDialogueHistory.h"
#include "Contracts/FOLDSaveParticipant.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FOLDDialogueMemory.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDDialogueMemory : public UGameInstanceSubsystem, public IFOLDSaveParticipant
{
	GENERATED_BODY()

public:
	virtual void CaptureSave(UFOLDSaveGame& Destination) const override;
	virtual bool ValidateSave(const UFOLDSaveGame& Source) const override;
	virtual void RestoreSave(const UFOLDSaveGame& Source) override;

	FGameplayTagContainer Recall(FGuid NPC) const { return Encounters.FindRef(NPC); }
	TSet<FGuid> RecallReplies(FGuid NPC, const FPrimaryAssetId& Dialogue) const;

private:
	friend struct FFOLDDialogueBridge;
	friend class FFOLDRuleScope;

	UPROPERTY()
	TMap<FGuid, FGameplayTagContainer> Encounters;

	UPROPERTY()
	FGameplayTagContainer Rewards;

	UPROPERTY()
	TMap<FGuid, FFOLDDialogueHistory> History;
};
