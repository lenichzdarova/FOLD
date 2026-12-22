#pragma once

#include "CoreMinimal.h"
#include "GameplayActors/FOLDCharacter.h"

#include "GameTimeSubsystem.generated.h"

UCLASS()
class FALLOUTOLD_API UGameTimeSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	void StartCombat(AFOLDCharacter*, AFOLDCharacter*);
};
