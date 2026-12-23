#pragma once

#include "CoreMinimal.h"
#include "SaveGame/FOLDSaveParticipant.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FOLDWorldState.generated.h"

class UFOLDCharacterInstance;

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDCondition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Conditions")
	FGameplayTagContainer Required;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Conditions")
	FGameplayTagContainer Forbidden;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Conditions")
	FGameplayTag Perk;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Conditions")
	FGameplayTag Skill;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Conditions", meta=(ClampMin="1"))
	int32 Rank = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Conditions")
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Conditions")
	int32 MinimumReputation = 0;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDConsequence
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Consequences")
	FGameplayTagContainer Add;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Consequences")
	FGameplayTagContainer Remove;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Consequences")
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Consequences")
	int32 ReputationDelta = 0;

	bool IsValid() const;
};

USTRUCT()
struct FFOLDScheduledEvent
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid ID;

	UPROPERTY()
	int64 Due = 0;

	UPROPERTY()
	FFOLDConsequence Effect;
};

USTRUCT()
struct FFOLDFactionRelation
{
	GENERATED_BODY()

	UPROPERTY()
	FGameplayTag First;

	UPROPERTY()
	FGameplayTag Second;

	UPROPERTY()
	int32 Attitude = 0;

	bool Matches(FGameplayTag A, FGameplayTag B) const;
};

// Serializable simulation. No world actors or timers are needed to process an unloaded location.
USTRUCT()
struct FALLOUTOLD_API FFOLDWorldState
{
	GENERATED_BODY()

	UPROPERTY()
	int64 Minutes = 0;

	UPROPERTY()
	FGameplayTagContainer Facts;

	UPROPERTY()
	TMap<FGameplayTag, int32> Reputation;

	UPROPERTY()
	TArray<FFOLDFactionRelation> Relations;

	UPROPERTY()
	TArray<FFOLDScheduledEvent> Events;

	bool IsValid() const;
	bool Meets(const FFOLDCondition& Condition, const UFOLDCharacterInstance* Subject) const;
	bool Apply(const FFOLDConsequence& Effect);
	FGuid Schedule(int64 Delay, const FFOLDConsequence& Effect);
	bool Advance(int64 Duration);
};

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
	bool Meets(const FFOLDCondition& Condition, const UFOLDCharacterInstance* Subject) const;

	UFUNCTION(BlueprintCallable, Category="World")
	bool Apply(const FFOLDConsequence& Effect) { return State.Apply(Effect); }

	UFUNCTION(BlueprintCallable, Category="World")
	FGuid Schedule(int64 Delay, const FFOLDConsequence& Effect) { return State.Schedule(Delay, Effect); }

	UFUNCTION(BlueprintCallable, Category="World")
	bool Cancel(FGuid EventID);

	UFUNCTION(BlueprintCallable, Category="World")
	bool Advance(int64 Duration) { return State.Advance(Duration); }

	UFUNCTION(BlueprintCallable, Category="World")
	bool SetRelation(FGameplayTag First, FGameplayTag Second, int32 Attitude);

	UFUNCTION(BlueprintPure, Category="World")
	int32 Relation(FGameplayTag First, FGameplayTag Second) const;

	UFUNCTION(BlueprintCallable, Category="World")
	bool SetCompanion(UFOLDCharacterInstance* Character, bool bRecruit);

private:
	friend struct FFOLDDialogueBridge;

	UPROPERTY()
	FFOLDWorldState State;
};
