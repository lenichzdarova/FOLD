#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameModeBase.h"
#include "FOLDGameMode.generated.h"

UCLASS(Abstract)
class FALLOUTOLD_API AFOLDGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFOLDGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	void ConfigureLevelAfterLoad();
	void HandlePlayerPartySpawn();
	FGameplayTag GetPlayerSpawnTag() const;
};
