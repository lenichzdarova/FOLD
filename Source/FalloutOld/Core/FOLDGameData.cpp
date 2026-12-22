#include "Core/FOLDGameData.h"

#include "GameplayAbilities/Abilities/FOLDGameplayAbilityInteract.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityMove.h"

UFOLDGameData::UFOLDGameData()
{
	DefaultCharacterAbilities.Add(UFOLDGameplayAbilityMove::StaticClass());
	DefaultCharacterAbilities.Add(UFOLDGameplayAbilityInteract::StaticClass());
}
