#include "Story/FOLDJournal.h"

#include "Character/FOLDCharacterInstance.h"
#include "SaveGame/FOLDSaveGame.h"
#include "World/FOLDWorldState.h"
#include "Engine/GameInstance.h"

bool UFOLDJournal::CanStart(UFOLDStoryDefinition* Story, UFOLDCharacterInstance* Speaker) const
{
	if (!IsValid(Story) || Story->bDialogue || !Story->IsPlayable()) return false;
	const auto ID = Story->GetPrimaryAssetId();
	if (!ID.IsValid() || Entries.Contains(ID)) return false;
	const auto* Registry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
	if (Speaker && (!Registry || !Registry->Owns(Speaker))) return false;
	if (Story->StartCondition.Rules.Groups.IsEmpty()) return true;
	const auto* State = GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>();
	return State && State->Meets(Story->StartCondition, Speaker);
}

bool UFOLDJournal::Start(UFOLDStoryDefinition* Story, UFOLDCharacterInstance* Speaker)
{
	if (!CanStart(Story, Speaker)) return false;
	auto& Entry = Entries.Add(Story->GetPrimaryAssetId());
	Entry.Definition = Story;
	Entry.Current = Story->Entry;
	if (const auto* State = GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>()) Entry.Refresh(*State);
	return true;
}

bool UFOLDJournal::CanChoose(UFOLDStoryDefinition* Story, FName ExpectedNode, FName Choice,
	UFOLDCharacterInstance* Speaker) const
{
	const auto* Entry = IsValid(Story) ? Entries.Find(Story->GetPrimaryAssetId()) : nullptr;
	const auto* State = GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>();
	const auto* Registry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
	return Entry && Entry->Definition == Story && State && Registry && Registry->Owns(Speaker)
		&& Entry->Resolve(ExpectedNode, Choice, Speaker, *State);
}

bool UFOLDJournal::Choose(UFOLDStoryDefinition* Story, FName ExpectedNode, FName Choice, UFOLDCharacterInstance* Speaker)
{
	auto* Entry = IsValid(Story) ? Entries.Find(Story->GetPrimaryAssetId()) : nullptr;
	auto* State = GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>();
	const auto* Registry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
	return Entry && Entry->Definition == Story && State && Registry && Registry->Owns(Speaker)
		&& Entry->Choose(ExpectedNode, Choice, Speaker, *State);
}

void UFOLDJournal::RefreshObjectives(const UFOLDWorldStateSubsystem& State)
{
	for (auto& Pair : Entries) Pair.Value.Refresh(State);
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
