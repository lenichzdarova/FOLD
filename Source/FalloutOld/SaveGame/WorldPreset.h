#pragma once

#include "CoreMinimal.h"
#include "WorldPreset.generated.h"

USTRUCT()
struct FALLOUTOLD_API FWorldPreset
{
	GENERATED_BODY()

	// Retain the timestamp serialized in existing campaign slots.
	UPROPERTY(SaveGame)
	FDateTime LastTimeVisited;
	UPROPERTY(SaveGame)
	TSet<FGuid> GameplayActorsID;
};
