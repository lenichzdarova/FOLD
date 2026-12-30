#pragma once

class UFOLDDialogueDefinition;
class UFOLDStoryDefinition;
class UFOLDItemDefinition;
class UFOLDCharacterDefinition;

namespace FOLDNightShift
{
	enum class EResident { Doctor, Warden, Merchant };
	bool StagePackages();
	void ConfigureQuest(UFOLDStoryDefinition& Quest);
	void ConfigureKey(UFOLDItemDefinition& Key);
	bool ConfigureResident(UFOLDCharacterDefinition& Type, EResident Role, UFOLDDialogueDefinition* Dialogue);
	void Doctor(UFOLDDialogueDefinition& Program, UFOLDStoryDefinition& Quest, UFOLDItemDefinition& Pack);
	void Warden(UFOLDDialogueDefinition& Program, UFOLDStoryDefinition& Quest, UFOLDItemDefinition& Pack, UFOLDItemDefinition& Aid);
}
