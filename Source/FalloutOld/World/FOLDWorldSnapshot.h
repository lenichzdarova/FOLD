#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Rules/FOLDConsequence.h"
#include "FOLDWorldSnapshot.generated.h"

class UFOLDCharacterInstance;
struct FFOLDCondition;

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
	int32 Karma = 0;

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
