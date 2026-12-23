#pragma once

#include "CoreMinimal.h"
#include "FOLDTactics.generated.h"

class AFOLDCharacter;

UCLASS()
class FALLOUTOLD_API UFOLDTactics : public UObject
{
	GENERATED_BODY()

public:
	void Act(AFOLDCharacter& Agent, const TArray<AFOLDCharacter*>& Candidates);

private:
	struct FObservation
	{
		FVector Position = FVector::ZeroVector;
		int32 TurnsLeft = 0;
	};

	TMap<TWeakObjectPtr<AFOLDCharacter>, FObservation> Memory;
};
