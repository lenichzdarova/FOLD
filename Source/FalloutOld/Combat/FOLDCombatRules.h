#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "FOLDCombatRules.generated.h"

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="FOLD Combat"))
class FALLOUTOLD_API UFOLDCombatRules : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, Category="Turns", meta=(ClampMin="0.05"))
	float DecisionInterval = 0.25f;

	UPROPERTY(Config, EditAnywhere, Category="Turns", meta=(ClampMin="1"))
	float ActionTimeout = 15.f;

	UPROPERTY(Config, EditAnywhere, Category="Journal", meta=(ClampMin="1"))
	int32 HistoryLimit = 64;

	UPROPERTY(Config, EditAnywhere, Category="Attack")
	int32 AttackCost = 3;

	UPROPERTY(Config, EditAnywhere, Category="Attack")
	float AttackRange = 700.f;

	UPROPERTY(Config, EditAnywhere, Category="Attack")
	float Damage = 6.f;
};
