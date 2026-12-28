#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FOLDCombatComponent.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="Combat")
	bool IsTakingTurn() const { return bTakingTurn; }

private:
	friend class UFOLDCombatSubsystem;
	bool bTakingTurn = false;
};
