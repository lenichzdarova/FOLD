#include "World/FOLDWorldSnapshot.h"

#include "Rules/FOLDRuleScope.h"

bool FFOLDFactionRelation::Matches(FGameplayTag A, FGameplayTag B) const
{
	return (First == A && Second == B) || (First == B && Second == A);
}

bool FFOLDWorldState::IsValid() const
{
	if (Minutes < 0 || !FMath::IsWithinInclusive(Karma, -1000, 1000)) return false;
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
	return FFOLDRuleScope::ForWorld(*this, Subject).Meets(Condition);
}

bool FFOLDWorldState::Apply(const FFOLDConsequence& Effect)
{
	if (!Effect.IsValid()) return false;
	Facts.RemoveTags(Effect.Remove);
	Facts.AppendTags(Effect.Add);
	Karma = int32(FMath::Clamp<int64>(int64(Karma) + Effect.KarmaDelta, -1000, 1000));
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
