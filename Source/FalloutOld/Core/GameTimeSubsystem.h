#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameTimeSubsystem.generated.h"

class AFOLDCharacter;

UCLASS()
class FALLOUTOLD_API UGameTimeSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Combat")
	void StartCombat(AFOLDCharacter* InstigatorCharacter, AFOLDCharacter* Opponent);

	UFUNCTION(BlueprintCallable, Category="Combat")
	void EndCombat();
};
