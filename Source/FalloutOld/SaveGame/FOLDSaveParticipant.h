#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "FOLDSaveParticipant.generated.h"

class UFOLDSaveGame;

UINTERFACE(MinimalAPI, meta=(CannotImplementInterfaceInBlueprint))
class UFOLDSaveParticipant : public UInterface
{
	GENERATED_BODY()
};

class FALLOUTOLD_API IFOLDSaveParticipant
{
	GENERATED_BODY()

public:
	virtual void CaptureSave(UFOLDSaveGame& Destination) const = 0;
	virtual bool ValidateSave(const UFOLDSaveGame& Source) const = 0;
	// Called only after every participant has validated the same snapshot. No callbacks.
	virtual void RestoreSave(const UFOLDSaveGame& Source) = 0;
};
