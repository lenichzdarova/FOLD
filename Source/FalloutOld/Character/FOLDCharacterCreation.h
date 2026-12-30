#pragma once

#include "CoreMinimal.h"

class UFOLDCharacterDefinition;
struct FFOLDIndividual;

// The same identity and mechanical traits are required for new and restored player records.
// Cosmetic keys and the starting allocation are checked separately, only during creation.
namespace FOLDCharacterCreation
{
	FALLOUTOLD_API FString CheckPlayer(const UFOLDCharacterDefinition& Type, const FFOLDIndividual& Person);
}
