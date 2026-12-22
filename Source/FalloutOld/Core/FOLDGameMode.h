#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FOLDGameMode.generated.h"

class UFOLDExperienceDefinition;

UCLASS(Abstract)
class FALLOUTOLD_API AFOLDGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFOLDGameMode();

	virtual void InitGameState() override;
	virtual void StartPlay() override;

private:
	bool ConfigureWorld(const UFOLDExperienceDefinition& Experience, FString& OutError);
	bool bStartingPlay = false;
};
