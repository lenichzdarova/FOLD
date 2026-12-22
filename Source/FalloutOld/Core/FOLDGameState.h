#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "FOLDGameState.generated.h"

class UFOLDExperienceManagerComponent;

UCLASS()
class FALLOUTOLD_API AFOLDGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AFOLDGameState();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Experience")
	TObjectPtr<UFOLDExperienceManagerComponent> ExperienceManager;
};
