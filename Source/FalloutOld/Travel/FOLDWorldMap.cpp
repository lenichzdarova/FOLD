#include "Travel/FOLDWorldMap.h"

#include "Core/Misc/FOLDStatics.h"
#include "Engine/World.h"

bool FFOLDRoute::PickDestination(FName From, int32 Roll, TSoftObjectPtr<UWorld>& OutMap, FGameplayTag& OutArrival) const
{
	if (From.IsNone() || From != UFOLDStatics::GetMapPackage(Origin)
		|| Destination.IsNull() || Minutes <= 0 || !FMath::IsWithinInclusive(Roll, 1, 100)
		|| !FMath::IsWithinInclusive(EncounterChance, 0, 100) || (EncounterChance > 0 && EncounterMap.IsNull()))
		return false;
	const bool bEncounter = Roll <= EncounterChance;
	OutMap = bEncounter ? EncounterMap : Destination;
	OutArrival = bEncounter ? FGameplayTag() : Arrival;
	return true;
}
