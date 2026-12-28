#pragma once

#include "CoreMinimal.h"
#include "Entities/FOLDEntity.h"
#include "FOLDTactics.generated.h"

class AFOLDCharacter;

UCLASS(meta=(DisplayName="Combat decision weights"))
class FALLOUTOLD_API UFOLDTacticsFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Tactics")
	float Aggression = 1.f;

	UPROPERTY(EditDefaultsOnly, Category="Tactics")
	float RetreatHealth = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category="Tactics")
	float SupportPerAlly = 0.05f;

	UPROPERTY(EditDefaultsOnly, Category="Tactics")
	float SupportRadius = 4.f;

	UPROPERTY(EditDefaultsOnly, Category="Tactics")
	float SightRadius = 20.f;

	UPROPERTY(EditDefaultsOnly, Category="Tactics")
	int32 MemoryRounds = 2;

	UPROPERTY(EditDefaultsOnly, Category="Tactics")
	float ReloadValue = 1.f;

	UPROPERTY(EditDefaultsOnly, Category="Tactics")
	float MovementValue = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category="Tactics")
	float FinishBonus = 2.f;
};

UCLASS()
class FALLOUTOLD_API UFOLDTactics : public UObject
{
	GENERATED_BODY()

public:
	bool Act(AFOLDCharacter& Agent, const TArray<AFOLDCharacter*>& Enemies, const TArray<AFOLDCharacter*>& Allies);

private:
	struct FObservation
	{
		FVector Position = FVector::ZeroVector;
		int32 LastRound = INDEX_NONE;
		int32 SwitchedRound = INDEX_NONE;
	};

	TMap<TWeakObjectPtr<AFOLDCharacter>, FObservation> Memory;
};
