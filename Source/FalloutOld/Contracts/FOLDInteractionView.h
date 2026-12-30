#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "FOLDInteractionView.generated.h"

class AFOLDCharacter;

UINTERFACE(MinimalAPI, meta=(CannotImplementInterfaceInBlueprint))
class UFOLDInteractionView : public UInterface
{
	GENERATED_BODY()
};

// Commands need an immediate acknowledgement. The local controller owns the presentation.
class FALLOUTOLD_API IFOLDInteractionView
{
	GENERATED_BODY()

public:
	static IFOLDInteractionView* Find(const UWorld* World);
	static bool BlocksCommands(const UWorld* World);

	virtual bool IsInteractionBlocked() = 0;
	virtual bool ConfirmGroupTravel(TFunction<void()> Accept) = 0;
	virtual bool RequestExchange(AFOLDCharacter& Actor, AActor& Target, bool bTrade) = 0;
};
