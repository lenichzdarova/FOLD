#include "Story/FOLDJournal.h"

#include "Character/FOLDCharacterInstance.h"
#include "SaveGame/FOLDSaveGame.h"
#include "Engine/GameInstance.h"

bool UFOLDStoryDefinition::IsPlayable() const
{
	if (!Nodes.Contains(Entry)) return false;
	for (const auto& Node : Nodes)
	{
		if (Node.Key.IsNone() || Node.Value.Choices.IsEmpty()) return false;
		for (const auto& Pair : Node.Value.Choices)
		{
			const auto& Choice = Pair.Value;
			if (Pair.Key.IsNone() || !Choice.Effect.IsValid() || Choice.Next == Node.Key
				|| (!Choice.Next.IsNone() && !Nodes.Contains(Choice.Next))) return false;
		}
	}
	return true;
}

bool FFOLDStoryInstance::Choose(FName ExpectedNode, FName Choice, const UFOLDCharacterInstance* Speaker,
	UFOLDWorldStateSubsystem& State)
{
	if (!IsValid(Definition) || Current.IsNone() || Current != ExpectedNode) return false;
	const auto* Node = Definition->Nodes.Find(Current);
	const auto* Selected = Node ? Node->Choices.Find(Choice) : nullptr;
	if (!Selected || (!Selected->Next.IsNone() && !Definition->Nodes.Contains(Selected->Next))
		|| !State.Meets(Selected->Condition, Speaker) || !State.Apply(Selected->Effect)) return false;
	Current = Selected->Next;
	return true;
}

bool UFOLDJournal::Start(UFOLDStoryDefinition* Story)
{
	if (!IsValid(Story) || !Story->IsPlayable()) return false;
	const auto ID = Story->GetPrimaryAssetId();
	if (!ID.IsValid()) return false;
	auto* Existing = Entries.Find(ID);
	if (Existing && (Existing->Definition != Story || !Story->bDialogue || !Existing->Current.IsNone())) return false;
	auto& Entry = Entries.FindOrAdd(ID);
	Entry.Definition = Story;
	Entry.Current = Story->Entry;
	return true;
}

bool UFOLDJournal::Choose(UFOLDStoryDefinition* Story, FName ExpectedNode, FName Choice, UFOLDCharacterInstance* Speaker)
{
	auto* Entry = IsValid(Story) ? Entries.Find(Story->GetPrimaryAssetId()) : nullptr;
	auto* State = GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>();
	const auto* Registry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
	return Entry && Entry->Definition == Story && State && Registry && Registry->Owns(Speaker)
		&& Entry->Choose(ExpectedNode, Choice, Speaker, *State);
}

void UFOLDJournal::CaptureSave(UFOLDSaveGame& Destination) const
{
	Destination.Stories = Entries;
}

bool UFOLDJournal::ValidateSave(const UFOLDSaveGame& Source) const
{
	for (const auto& Pair : Source.Stories)
	{
		const auto& Entry = Pair.Value;
		if (!IsValid(Entry.Definition) || Entry.Definition->GetPrimaryAssetId() != Pair.Key
			|| !Entry.Definition->IsPlayable()
			|| (!Entry.Current.IsNone() && !Entry.Definition->Nodes.Contains(Entry.Current))) return false;
	}
	return true;
}

void UFOLDJournal::RestoreSave(const UFOLDSaveGame& Source)
{
	Entries = Source.Stories;
}
