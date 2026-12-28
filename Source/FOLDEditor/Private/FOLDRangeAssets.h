#pragma once

#include "FOLDAssetSetup.h"

class UFOLDCharacterDefinition;
class UFOLDItemDefinition;
class UFOLDExperienceDefinition;

namespace FOLDFoundation
{
	inline constexpr TCHAR Settlement[] = TEXT("/Game/Maps/L_FOLDSettlement");
	inline constexpr TCHAR Depot[] = TEXT("/Game/Maps/L_FOLDDepot");

	struct FRangeCast
	{
		UFOLDCharacterDefinition* Hero = nullptr;
		UFOLDCharacterDefinition* Guard = nullptr;
		UFOLDCharacterDefinition* Medic = nullptr;
		UFOLDCharacterDefinition* Trader = nullptr;
		UFOLDItemDefinition* Medicine = nullptr;
		UFOLDItemDefinition* Key = nullptr;
		FString Map = SandboxMap;
		FString Exit;
	};

	bool PrepareSettlement(EMode Mode, FAssetSetup& Setup, UFOLDExperienceDefinition& Experience, FString& Error);
	bool PrepareRangeMap(EMode Mode, const FRangeCast& Characters, UFOLDExperienceDefinition& Experience, FString& Error);
}
