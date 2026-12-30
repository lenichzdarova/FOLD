#pragma once

#include "CoreMinimal.h"
#include "Contracts/FOLDSaveParticipant.h"
#include "Rules/FOLDCondition.h"
#include "World/FOLDWorldSnapshot.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FOLDWorldState.generated.h"

class UFOLDCharacterInstance;

UCLASS()
class FALLOUTOLD_API UFOLDWorldStateSubsystem : public UGameInstanceSubsystem, public IFOLDSaveParticipant
{
	GENERATED_BODY()

public:
	virtual void CaptureSave(UFOLDSaveGame& Destination) const override;
	virtual bool ValidateSave(const UFOLDSaveGame& Source) const override;
	virtual void RestoreSave(const UFOLDSaveGame& Source) override;

	UFUNCTION(BlueprintPure, Category="World")
	int64 GetMinutes() const { return State.Minutes; }

	UFUNCTION(BlueprintPure, Category="World")
	int32 Reputation(FGameplayTag Faction) const { return State.Reputation.FindRef(Faction); }

	UFUNCTION(BlueprintPure, Category="World")
	int32 Karma() const { return State.Karma; }

	UFUNCTION(BlueprintPure, Category="World")
	bool Meets(const FFOLDCondition& Condition, const UFOLDCharacterInstance* Subject) const;

	UFUNCTION(BlueprintCallable, Category="World")
	bool Apply(const FFOLDConsequence& Effect);

	bool HasFact(FGameplayTag Fact) const { return State.Facts.HasTagExact(Fact); }

	UFUNCTION(BlueprintCallable, Category="World")
	FGuid Schedule(int64 Delay, const FFOLDConsequence& Effect) { return State.Schedule(Delay, Effect); }

	UFUNCTION(BlueprintCallable, Category="World")
	bool Cancel(FGuid EventID);

	UFUNCTION(BlueprintCallable, Category="World")
	bool Advance(int64 Duration);

	UFUNCTION(BlueprintCallable, Category="World")
	bool SetRelation(FGameplayTag First, FGameplayTag Second, int32 Attitude);

	UFUNCTION(BlueprintPure, Category="World")
	int32 Relation(FGameplayTag First, FGameplayTag Second) const;

	UFUNCTION(BlueprintPure, Category="World")
	bool CanSetCompanion(UFOLDCharacterInstance* Character, bool bRecruit) const;

	UFUNCTION(BlueprintCallable, Category="World")
	bool SetCompanion(UFOLDCharacterInstance* Character, bool bRecruit);

private:
	friend struct FFOLDDialogueBridge;
	friend class FFOLDRuleScope;

	UPROPERTY()
	FFOLDWorldState State;
};
