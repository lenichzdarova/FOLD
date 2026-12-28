#pragma once

#include "FOLDAssetSetup.h"

class UFOLDCharacterDefinition;
class UFOLDExperienceDefinition;

namespace FOLDFoundation
{
	struct FRangeCast
	{
		UFOLDCharacterDefinition* Hero = nullptr;
		UFOLDCharacterDefinition* Guard = nullptr;
		UFOLDCharacterDefinition* Medic = nullptr;
	};

	bool PrepareRangeMap(EMode Mode, const FRangeCast& Characters, UFOLDExperienceDefinition& Experience, FString& Error);
}
