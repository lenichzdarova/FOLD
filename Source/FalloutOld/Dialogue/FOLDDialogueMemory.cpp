#include "Dialogue/FOLDDialogueMemory.h"

#include "SaveGame/FOLDSaveGame.h"

void UFOLDDialogueMemory::CaptureSave(UFOLDSaveGame& Destination) const
{
	Destination.DialogueMemory = Encounters;
	Destination.DialogueRewards = Rewards;
}

bool UFOLDDialogueMemory::ValidateSave(const UFOLDSaveGame& Source) const
{
	for (const auto& Entry : Source.DialogueMemory)
	{
		if (!Source.Characters.Contains(Entry.Key)) return false;
	}
	return true;
}

void UFOLDDialogueMemory::RestoreSave(const UFOLDSaveGame& Source)
{
	Encounters = Source.DialogueMemory;
	Rewards = Source.DialogueRewards;
}
