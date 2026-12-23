#include "World/FOLDWorldState.h"

#include "Character/FOLDCharacterInstance.h"
#include "SaveGame/FOLDSaveGame.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"

bool FFOLDConsequence::IsValid() const
{
	return !Add.HasAnyExact(Remove) && (ReputationDelta == 0 || Faction.IsValid());
}

bool FFOLDFactionRelation::Matches(FGameplayTag A, FGameplayTag B) const
{
	return (First == A && Second == B) || (First == B && Second == A);
}

bool FFOLDWorldState::IsValid() const
{
	if (Minutes < 0) return false;
	int64 Previous = Minutes;
	TSet<FGuid> Seen;
	for (const auto& Event : Events)
	{
		if (!Event.ID.IsValid() || Seen.Contains(Event.ID) || Event.Due < Previous
			|| Event.Due <= Minutes || !Event.Effect.IsValid()) return false;
		Seen.Add(Event.ID);
		Previous = Event.Due;
	}
	for (const auto& Entry : Reputation)
	{
		if (!Entry.Key.IsValid() || !FMath::IsWithinInclusive(Entry.Value, -100, 100)) return false;
	}
	for (const auto& Entry : Relations)
	{
		if (!Entry.First.IsValid() || !Entry.Second.IsValid() || Entry.First == Entry.Second
			|| !FMath::IsWithinInclusive(Entry.Attitude, -100, 100)) return false;
	}
	return true;
}

bool FFOLDWorldState::Meets(const FFOLDCondition& Condition, const UFOLDCharacterInstance* Subject) const
{
	if (!Facts.HasAllExact(Condition.Required) || Facts.HasAnyExact(Condition.Forbidden)) return false;
	if (Condition.Perk.IsValid() && (!::IsValid(Subject) || !Subject->Progression.Perks.HasTagExact(Condition.Perk))) return false;
	if (Condition.Skill.IsValid() && (!::IsValid(Subject) || Condition.Rank <= 0
		|| Subject->Progression.Skills.FindRef(Condition.Skill) < Condition.Rank)) return false;
	return !Condition.Faction.IsValid() || Reputation.FindRef(Condition.Faction) >= Condition.MinimumReputation;
}

bool FFOLDWorldState::Apply(const FFOLDConsequence& Effect)
{
	if (!Effect.IsValid()) return false;
	Facts.RemoveTags(Effect.Remove);
	Facts.AppendTags(Effect.Add);
	if (Effect.ReputationDelta)
	{
		auto& Value = Reputation.FindOrAdd(Effect.Faction);
		Value = static_cast<int32>(FMath::Clamp<int64>(int64(Value) + Effect.ReputationDelta, -100, 100));
	}
	return true;
}

FGuid FFOLDWorldState::Schedule(int64 Delay, const FFOLDConsequence& Effect)
{
	if (Delay <= 0 || Minutes > MAX_int64 - Delay || !Effect.IsValid()) return {};
	FFOLDScheduledEvent Event;
	Event.ID = FGuid::NewGuid();
	Event.Due = Minutes + Delay;
	Event.Effect = Effect;
	// Equal deadlines execute in submission order, including after reload.
	int32 Index = Events.Num();
	while (Index > 0 && Events[Index - 1].Due > Event.Due) --Index;
	Events.Insert(Event, Index);
	return Event.ID;
}

bool FFOLDWorldState::Advance(int64 Duration)
{
	if (Duration <= 0 || Minutes > MAX_int64 - Duration) return false;
	Minutes += Duration;
	int32 Count = 0;
	while (Count < Events.Num() && Events[Count].Due <= Minutes)
	{
		Apply(Events[Count].Effect);
		++Count;
	}
	if (Count) Events.RemoveAt(0, Count);
	return true;
}

bool UFOLDWorldStateSubsystem::Meets(const FFOLDCondition& Condition, const UFOLDCharacterInstance* Subject) const
{
	return State.Meets(Condition, Subject);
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
