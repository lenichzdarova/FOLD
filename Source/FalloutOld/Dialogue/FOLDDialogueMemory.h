#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "SaveGame/FOLDSaveParticipant.h"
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

private:
	friend struct FFOLDDialogueBridge;
	friend class FFOLDRuleScope;

	UPROPERTY()
	TMap<FGuid, FGameplayTagContainer> Encounters;

	UPROPERTY()
	FGameplayTagContainer Rewards;
};
