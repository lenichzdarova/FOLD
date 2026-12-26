#include "Combat/FOLDEncounterRoster.h"

#include "GameplayActors/FOLDCharacter.h"

bool UFOLDEncounterRoster::ResolveTeams_Implementation(AFOLDCharacter* Instigator, AFOLDCharacter* Opponent,
	TArray<AFOLDCharacter*>& Allies, TArray<AFOLDCharacter*>& Opponents) const
{
	Allies.Reset();
	Opponents.Reset();
	if (!IsValid(Instigator) || !IsValid(Opponent) || Instigator == Opponent) return false;
	Allies.Add(Instigator);
	Opponents.Add(Opponent);
	return true;
}
