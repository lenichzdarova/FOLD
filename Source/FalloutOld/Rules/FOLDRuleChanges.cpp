#include "Rules/FOLDRuleChanges.h"

#include "Items/FOLDItem.h"
#include "Story/FOLDStoryDefinition.h"

bool FFOLDRuleChange::IsConfigured() const
{
	switch (Kind)
	{
	case EFOLDChange::GiveItem:
	case EFOLDChange::TakeItem: return IsValid(Item) && Item->MaxStackSize > 0 && Amount > 0;
	case EFOLDChange::Experience: return Amount > 0;
	case EFOLDChange::Schedule: return Amount > 0 && Delayed.IsValid();
	case EFOLDChange::Recruit:
	case EFOLDChange::Dismiss: return true;
	case EFOLDChange::SetStage: return IsValid(Quest) && !Quest->bDialogue && Quest->IsPlayable() && !Stage.IsNone() && Quest->Nodes.Contains(Stage);
	case EFOLDChange::CompleteQuest:
	case EFOLDChange::StartQuest: return IsValid(Quest) && !Quest->bDialogue && Quest->IsPlayable();
	default: return Tag.IsValid();
	}
}

bool FFOLDChanges::IsConfigured() const
{
	for (const auto& Action : Actions) if (!Action.IsConfigured()) return false;
	return true;
}

bool FFOLDRulePlan::Apply(const FFOLDChanges& Changes)
{
	if (Changes.Actions.IsEmpty()) return true;
	const auto Key = Changes.OncePerCampaign;
	if (Key.IsValid() && State.Rewards.HasTagExact(Key)) return true;

	FFOLDRulePlan Candidate = *this;
	for (const auto& Action : Changes.Actions)
	{
		if (!Action.IsConfigured() || !Candidate.ApplyOne(Action)) return false;
	}
	if (Key.IsValid()) Candidate.State.Rewards.AddTag(Key);
	*this = MoveTemp(Candidate);
	return true;
}

bool FFOLDRulePlan::ApplyOne(const FFOLDRuleChange& Action)
{
	const auto Key = Action.Tag;
	switch (Action.Kind)
	{
	case EFOLDChange::SetFact: State.Facts.AddTag(Key); break;
	case EFOLDChange::ClearFact: State.Facts.RemoveTag(Key); break;
	case EFOLDChange::Remember: State.Memory.AddTag(Key); break;
	case EFOLDChange::Forget: State.Memory.RemoveTag(Key); break;
	case EFOLDChange::SetLocal: State.Local.AddTag(Key); break;
	case EFOLDChange::ClearLocal: State.Local.RemoveTag(Key); break;
	case EFOLDChange::Reputation:
	{
		int32& Value = State.Reputation.FindOrAdd(Key);
		Value = static_cast<int32>(FMath::Clamp<int64>(int64(Value) + Action.Amount, -100, 100));
		break;
	}
	case EFOLDChange::TakeItem:
		if (State.Hero.Items.FindRef(Action.Item) < Action.Amount) return false;
		State.Hero.Items.FindOrAdd(Action.Item) -= Action.Amount;
		break;
	case EFOLDChange::GiveItem:
		if (State.Hero.Items.FindRef(Action.Item) > MAX_int64 - Action.Amount) return false;
		State.Hero.Items.FindOrAdd(Action.Item) += Action.Amount;
		break;
	case EFOLDChange::Experience:
	{
		const auto& Rules = State.Advancement;
		if (!Rules.IsValid() || State.Experience < 0 || State.Experience > MAX_int32 - Action.Amount) return false;
		const int32 Endurance = State.BaseEndurance < 0 ? State.Hero.Attributes.Endurance : State.BaseEndurance;
		if (!FMath::IsWithinInclusive(Endurance, 1, 10)) return false;
		const int32 Gained = Rules.LevelAt(State.Experience + Action.Amount) - Rules.LevelAt(State.Experience);
		const int32 Growth = Gained * Rules.HealthPerLevel(Endurance);
		if (State.Hero.Health > MAX_int32 - Growth) return false;
		State.Experience += Action.Amount;
		State.Hero.Level = Rules.LevelAt(State.Experience);
		if (State.Hero.Health > 0) State.Hero.Health += Growth;
		break;
	}
	case EFOLDChange::StartQuest:
		// Use the prepared snapshot, including earlier changes in this same transaction.
		if (!State.bHasJournal || State.Quests.Contains(Action.Quest)
			|| !Action.Quest->StartCondition.MeetsPrepared(State)) return false;
		State.Quests.Add(Action.Quest, Action.Quest->Entry);
		break;
	case EFOLDChange::SetStage:
	case EFOLDChange::CompleteQuest:
		if (const auto* Current = Action.Quest->Nodes.Find(State.Quests.FindRef(Action.Quest));
			!Current || Current->bFailed) return false;
		State.Quests.Add(Action.Quest, Action.Kind == EFOLDChange::SetStage ? Action.Stage : NAME_None);
		break;
	case EFOLDChange::Recruit:
	case EFOLDChange::Dismiss:
		State.bNPCInParty = Action.Kind == EFOLDChange::Recruit;
		break;
	case EFOLDChange::Schedule:
		if (State.Minutes > MAX_int64 - Action.Amount) return false;
		Scheduled.Add(Action);
		break;
	default: return false;
	}
	return true;
}
