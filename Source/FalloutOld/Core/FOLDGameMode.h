#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FOLDGameMode.generated.h"

class UFOLDExperienceDefinition;

UCLASS(Blueprintable)
class FALLOUTOLD_API AFOLDGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFOLDGameMode();

	virtual void InitGameState() override;
	virtual void StartPlay() override;

	const FString& GetStartupFailure() const { return StartupFailure; }

private:
	void OnExperienceLoaded();
	void TryStartPlay();
	void CancelPendingRequests();
	void RejectStartup(const FString& Reason);
	bool ConfigureWorld(const UFOLDExperienceDefinition& Experience, FString& OutError);
	FString StartupFailure;
	bool bStartRequested = false;
	bool bStarted = false;
};
