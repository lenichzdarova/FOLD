#pragma once

#include "CoreMinimal.h"

class AFOLDCharacter;
class UFOLDItemInstance;
class UFOLDInventory;

namespace FOLDUseItem
{
	bool CanTreat(const AFOLDCharacter& Actor, const AFOLDCharacter& Patient, const UFOLDItemInstance* Item);
	bool Treat(AFOLDCharacter& Actor, AFOLDCharacter& Patient, UFOLDItemInstance* Item);
}
