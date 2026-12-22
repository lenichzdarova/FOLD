#include "Core/FOLDGameState.h"

#include "Core/Experience/FOLDExperienceManagerComponent.h"

AFOLDGameState::AFOLDGameState()
{
	ExperienceManager = CreateDefaultSubobject<UFOLDExperienceManagerComponent>(TEXT("ExperienceManager"));
}
