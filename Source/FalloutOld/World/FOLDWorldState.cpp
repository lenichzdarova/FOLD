#include "World/FOLDWorldState.h"
#include "GameplayActors/FOLDCharacter.h"

#include "Character/FOLDCharacterInstance.h"
#include "SaveGame/FOLDSaveGame.h"
#include "Story/FOLDJournal.h"
#include "Rules/FOLDRuleScope.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"

bool UFOLDWorldStateSubsystem::Meets(const FFOLDCondition& Condition, const UFOLDCharacterInstance* Subject) const
{
	return FFOLDRuleScope::ForWorld(State, Subject, GetGameInstance()).Meets(Condition);
}

bool UFOLDWorldStateSubsystem::Apply(const FFOLDConsequence& Effect)
{
	if (!State.Apply(Effect)) return false;
	if (auto* Journal = UGameInstance::GetSubsystem<UFOLDJournal>(GetGameInstance())) Journal->RefreshObjectives(*this);
	return true;
}

bool UFOLDWorldStateSubsystem::Advance(int64 Duration)
{
	const int32 Pending = State.Events.Num();
	if (!State.Advance(Duration)) return false;
	if (State.Events.Num() != Pending)
		if (auto* Journal = UGameInstance::GetSubsystem<UFOLDJournal>(GetGameInstance())) Journal->RefreshObjectives(*this);
	return true;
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

bool UFOLDWorldStateSubsystem::CanSetCompanion(UFOLDCharacterInstance* Character, bool bRecruit) const
{
	const auto* Party = UFOLDStatics::GetPlayerParty(GetWorld());
	const auto* Registry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
	if (!Party || !Registry || !Registry->Owns(Character)) return false;
	const auto* Actor = Cast<AFOLDCharacter>(Character->GetRepresentation());
	if (!IsValid(Actor) || Actor->GetWorld() != GetWorld() || (bRecruit && Actor->Health->bDead)) return false;
	const auto* Player = Registry->FindCharacter(Party->GetPlayerID());
	return Player && Party->CanChangeCompanion(Character->GetInstanceID(), bRecruit,
		bRecruit ? Player->ReadStats().CompanionLimit : 0);
}

bool UFOLDWorldStateSubsystem::SetCompanion(UFOLDCharacterInstance* Character, bool bRecruit)
{
	if (!CanSetCompanion(Character, bRecruit)) return false;
	auto* Party = UFOLDStatics::GetPlayerParty(this);
	const FGuid ID = Character->GetInstanceID();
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
