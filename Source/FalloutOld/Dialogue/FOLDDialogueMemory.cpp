#include "Dialogue/FOLDDialogueMemory.h"

#include "SaveGame/FOLDSaveGame.h"

TSet<FGuid> UFOLDDialogueMemory::RecallReplies(FGuid NPC, const FPrimaryAssetId& Dialogue) const
{
	const auto* Record = History.Find(NPC);
	const auto* Replies = Record ? Record->Conversations.Find(Dialogue) : nullptr;
	return Replies ? Replies->Chosen : TSet<FGuid>();
}

void UFOLDDialogueMemory::CaptureSave(UFOLDSaveGame& Destination) const
{
	Destination.DialogueMemory = Encounters;
	Destination.DialogueRewards = Rewards;
	Destination.DialogueHistory = History;
}

bool UFOLDDialogueMemory::ValidateSave(const UFOLDSaveGame& Source) const
{
	for (const auto& Entry : Source.DialogueMemory)
	{
		if (!Source.Characters.Contains(Entry.Key)) return false;
	}
	for (const auto& Entry : Source.DialogueHistory)
	{
		if (!Source.Characters.Contains(Entry.Key)) return false;
		for (const auto& Conversation : Entry.Value.Conversations)
		{
			if (!Conversation.Key.IsValid() || Conversation.Value.Chosen.Contains(FGuid())) return false;
		}
	}
	return true;
}

void UFOLDDialogueMemory::RestoreSave(const UFOLDSaveGame& Source)
{
	Encounters = Source.DialogueMemory;
	Rewards = Source.DialogueRewards;
	History = Source.DialogueHistory;
}
