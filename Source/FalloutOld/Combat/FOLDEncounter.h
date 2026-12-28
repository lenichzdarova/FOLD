#pragma once

#include "CoreMinimal.h"
#include "Combat/FOLDTurnManager.h"
#include "FOLDEncounter.generated.h"

class AFOLDCharacter;

UCLASS()
class FALLOUTOLD_API UFOLDEncounter : public UObject
{
	GENERATED_BODY()

public:
	struct FParticipant
	{
		TWeakObjectPtr<AFOLDCharacter> Character;
		bool bNPC = false;
	};

	const FParticipant* Find(const AActor* Actor) const;
	AFOLDCharacter* Active() const;
	void Advance();

	TArray<FParticipant> Order;
	FFOLDTurnManager Turns;
	int32 Initiator = 0;
};
