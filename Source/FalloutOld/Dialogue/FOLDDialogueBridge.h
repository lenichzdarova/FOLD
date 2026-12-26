#pragma once

#include "CoreMinimal.h"
#include "Rules/FOLDRuleChanges.h"

class AFOLDCharacter;
class UFOLDCharacterInstance;
class UFOLDDialogueMemory;
class UFOLDJournal;
class UFOLDParty;
class UFOLDWorldStateSubsystem;

// Stack-only adapter. Read and commit run synchronously on the game thread.
struct FFOLDDialogueBridge
{
	bool Read(AFOLDCharacter* Player, AFOLDCharacter* Target, FFOLDRuleContext& Out);
	bool ReadHistory(const FPrimaryAssetId& Dialogue, FFOLDRuleContext& Out);
	bool Commit(const FFOLDRuleContext& Before, const FFOLDRulePlan& Plan);

private:
	FPrimaryAssetId Conversation;
	UFOLDCharacterInstance* Hero = nullptr;
	UFOLDCharacterInstance* NPC = nullptr;
	UFOLDParty* Party = nullptr;
	UFOLDDialogueMemory* Memory = nullptr;
	UFOLDWorldStateSubsystem* Simulation = nullptr;
	UFOLDJournal* Journal = nullptr;
};
