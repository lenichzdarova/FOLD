#include "World/FOLDWorldState.h"

#include "Character/FOLDCharacterInstance.h"
#include "SaveGame/FOLDSaveGame.h"
#include "Rules/FOLDRuleScope.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"

bool UFOLDWorldStateSubsystem::Meets(const FFOLDCondition& Condition, const UFOLDCharacterInstance* Subject) const
{
	return FFOLDRuleScope::ForWorld(State, Subject, GetGameInstance()).Meets(Condition);
}

bool UFOLDWorldStateSubsystem::Cancel(FGuid EventID)
{
	return State.Events.RemoveAll([EventID](const FFOLDScheduledEvent& Event) { return Event.ID == EventID; }) != 0;
}

bool UFOLDWorldStateSubsystem::SetRelation(FGameplayTag First, FGameplayTag Second, int32 Attitude)
{
	if (!First.IsValid() || !Second.IsValid() || First == Second || !FMath::IsWithinInclusive(Attitude, -100, 100))
		return false;
	for (auto& Entry : State.Relations)
	{
		if (Entry.Matches(First, Second))
		{
			Entry.Attitude = Attitude;
			return true;
		}
	}
	auto& Entry = State.Relations.AddDefaulted_GetRef();
	Entry.First = First;
	Entry.Second = Second;
	Entry.Attitude = Attitude;
	return true;
}

int32 UFOLDWorldStateSubsystem::Relation(FGameplayTag First, FGameplayTag Second) const
{
	for (const auto& Entry : State.Relations)
	{
		if (Entry.Matches(First, Second)) return Entry.Attitude;
	}
	return 0;
}

bool UFOLDWorldStateSubsystem::SetCompanion(UFOLDCharacterInstance* Character, bool bRecruit)
{
	auto* Party = UFOLDStatics::GetPlayerParty(this);
	const auto* Registry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
	if (!Party || !Registry || !Registry->Owns(Character) || !IsValid(Character->GetRepresentation())
		|| Character->GetRepresentation()->GetWorld() != GetWorld()) return false;
	const FGuid ID = Character->GetInstanceID();
	if (Party->ContainsMember(ID) == bRecruit) return false;
	if (bRecruit)
	{
		const auto Members = Party->GetMembers();
		const auto* Leader = Members.IsEmpty() ? nullptr : Registry->FindCharacter(Members[0]);
		if (!Leader || Members.Num() - 1 >= Leader->ReadStats().CompanionLimit) return false;
	}
	if (bRecruit) Party->AddMember(ID);
	else Party->RemoveMember(ID);
	return Party->ContainsMember(ID) == bRecruit;
}

void UFOLDWorldStateSubsystem::CaptureSave(UFOLDSaveGame& Destination) const
{
	Destination.Simulation = State;
}

bool UFOLDWorldStateSubsystem::ValidateSave(const UFOLDSaveGame& Source) const
{
	return Source.Simulation.IsValid();
}

void UFOLDWorldStateSubsystem::RestoreSave(const UFOLDSaveGame& Source)
{
	State = Source.Simulation;
}
