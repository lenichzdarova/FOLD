#include "Rules/FOLDRules.h"

#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Items/FOLDItem.h"
#include "Story/FOLDStoryDefinition.h"

namespace
{
	bool CompareValue(int64 Actual, EFOLDCompare Comparison, int32 Threshold)
	{
		switch (Comparison)
		{
		case EFOLDCompare::AtLeast: return Actual >= Threshold;
		case EFOLDCompare::AtMost: return Actual <= Threshold;
		case EFOLDCompare::Equal: return Actual == Threshold;
		case EFOLDCompare::NotEqual: return Actual != Threshold;
		case EFOLDCompare::Greater: return Actual > Threshold;
		case EFOLDCompare::Less: return Actual < Threshold;
		}
		return false;
	}
}

bool UFOLDRuleQuery::TryRead_Implementation(const FFOLDRuleContext& Inputs, FGameplayTag Key, int64& Value) const
{
	return false;
}

TMap<FGameplayTag, int64> UFOLDRuleInputSource::Gather_Implementation(AActor* Hero, AActor* NPC) const
{
	return {};
}

bool FFOLDRuleContext::Collect(const TArray<TObjectPtr<UFOLDRuleInputSource>>& Sources, AActor* Player, AActor* Target)
{
	TMap<FGameplayTag, int64> Pending;
	for (const auto& Source : Sources)
	{
		if (!IsValid(Source)) return false;
		for (const auto& Pair : Source->Gather(Player, Target))
		{
			// Duplicate keys would otherwise make checks depend on provider order.
			if (!Pair.Key.IsValid() || Pending.Contains(Pair.Key)) return false;
			Pending.Add(Pair.Key, Pair.Value);
		}
	}
	Parameters = MoveTemp(Pending);
	return true;
}

bool FFOLDValueSource::IsConfigured() const
{
	switch (Source)
	{
	case EFOLDValue::Item:
	case EFOLDValue::Equipped: return IsValid(Item);
	case EFOLDValue::Companion: return IsValid(Companion);
	case EFOLDValue::QuestStage: return IsValid(Quest) && !Stage.IsNone() && Quest->Nodes.Contains(Stage);
	case EFOLDValue::QuestStarted:
	case EFOLDValue::QuestCompleted: return IsValid(Quest);
	case EFOLDValue::Custom: return IsValid(Query);
	case EFOLDValue::Parameter:
	case EFOLDValue::Skill:
	case EFOLDValue::Perk:
	case EFOLDValue::PerkRank:
	case EFOLDValue::Trait:
	case EFOLDValue::Fact:
	case EFOLDValue::Memory:
	case EFOLDValue::Local:
	case EFOLDValue::Rewarded:
	case EFOLDValue::Reputation: return Tag.IsValid();
	default: return true;
	}
}

TOptional<int64> FFOLDValueSource::Read(const FFOLDRuleContext& Context) const
{
	if (!IsConfigured()) return {};
	// A missing domain must not become zero and pass a Less, Equal or negated check.
	auto Available = [](bool bPresent, int64 Value) -> TOptional<int64>
	{
		if (!bPresent) return {};
		return Value;
	};
	switch (Source)
	{
	case EFOLDValue::Reputation: return Available(Context.bHasWorld, Context.Reputation.FindRef(Tag));
	case EFOLDValue::Fact: return Available(Context.bHasWorld, Context.Facts.HasTagExact(Tag));
	case EFOLDValue::Karma: return Available(Context.bHasWorld, Context.Karma);
	case EFOLDValue::Hour: return Available(Context.bHasWorld, Context.Minutes / 60 % 24);
	case EFOLDValue::Companion: return Available(Context.bHasParty, Context.Companions.Contains(Companion));
	case EFOLDValue::InParty: return Available(Context.bHasParty && Context.NPC.bPresent, Context.bNPCInParty);
	case EFOLDValue::QuestStarted: return Available(Context.bHasJournal, Context.Quests.Contains(Quest));
	case EFOLDValue::QuestStage: return Available(Context.bHasJournal, Context.Quests.FindRef(Quest) == Stage);
	case EFOLDValue::QuestCompleted:
		return Available(Context.bHasJournal, Context.Quests.Contains(Quest) && Context.Quests.FindRef(Quest).IsNone());
	case EFOLDValue::Memory: return Available(Context.bHasMemory && Context.NPC.bPresent, Context.Memory.HasTagExact(Tag));
	case EFOLDValue::Local: return Available(Context.bHasConversation, Context.Local.HasTagExact(Tag));
	case EFOLDValue::Rewarded: return Available(Context.bHasMemory, Context.Rewards.HasTagExact(Tag));
	case EFOLDValue::Parameter:
		if (const int64* Value = Context.Parameters.Find(Tag)) return *Value;
		return {};
	case EFOLDValue::Custom:
	{
		int64 Value = 0;
		if (Query->TryRead(Context, Tag, Value)) return Value;
		return {};
	}
	default: break;
	}

	const auto& Actor = bUseNPC ? Context.NPC : Context.Hero;
	if (!Actor.bPresent) return {};
	const auto& Stats = Actor.Attributes;
	switch (Source)
	{
	case EFOLDValue::Intelligence: return Stats.Intelligence;
	case EFOLDValue::Strength: return Stats.Strength;
	case EFOLDValue::Perception: return Stats.Perception;
	case EFOLDValue::Endurance: return Stats.Endurance;
	case EFOLDValue::Charisma: return Stats.Charisma;
	case EFOLDValue::Agility: return Stats.Agility;
	case EFOLDValue::Luck: return Stats.Luck;
	case EFOLDValue::Level: return Actor.Level;
	case EFOLDValue::Health: return Actor.Health;
	case EFOLDValue::Skill: return Actor.Skills.FindRef(Tag);
	case EFOLDValue::Perk: return Actor.Perks.HasTagExact(Tag) || Actor.PerkRanks.FindRef(Tag) > 0;
	case EFOLDValue::PerkRank: return Actor.PerkRanks.FindRef(Tag);
	case EFOLDValue::Trait: return Actor.Traits.HasTagExact(Tag);
	case EFOLDValue::Item: return Actor.Items.FindRef(Item);
	case EFOLDValue::Equipped: return Actor.Equipped.Contains(Item);
	default: return {};
	}
}

FString FFOLDValueSource::DescribeSource() const
{
	const auto Name = StaticEnum<EFOLDValue>()->GetNameStringByValue(int64(Source));
	switch (Source)
	{
	case EFOLDValue::Item:
	case EFOLDValue::Equipped: return Name + TEXT(" ") + GetNameSafe(Item.Get());
	case EFOLDValue::Companion: return Name + TEXT(" ") + GetNameSafe(Companion.Get());
	case EFOLDValue::QuestStage: return Name + TEXT(" ") + GetNameSafe(Quest.Get()) + TEXT(" ") + Stage.ToString();
	case EFOLDValue::QuestStarted:
	case EFOLDValue::QuestCompleted: return Name + TEXT(" ") + GetNameSafe(Quest.Get());
	case EFOLDValue::Custom: return Name + TEXT(" ") + GetNameSafe(Query.Get()) + TEXT(" ") + Tag.ToString();
	default: return Tag.IsValid() ? Name + TEXT(" ") + Tag.ToString() : Name;
	}
}

EFOLDVerdict FFOLDPredicate::Test(const FFOLDRuleContext& Context, TArray<FString>* Trace) const
{
	const auto Result = Read(Context);
	if (!Result.IsSet())
	{
		if (Trace) Trace->Add(TEXT("Нет данных   ") + DescribeSource());
		return EFOLDVerdict::Unresolved;
	}
	const int64 Actual = Result.GetValue();
	const bool bPass = CompareValue(Actual, Comparison, Threshold);
	if (Trace)
	{
		Trace->Add(FString::Printf(TEXT("%s %s = %lld (%s %d)"), bPass ? TEXT("+") : TEXT("−"),
			*DescribeSource(), static_cast<long long>(Actual),
			*StaticEnum<EFOLDCompare>()->GetNameStringByValue(int64(Comparison)), Threshold));
	}
	return bPass ? EFOLDVerdict::Pass : EFOLDVerdict::Fail;
}

bool FFOLDRules::IsConfigured() const
{
	for (const auto& Group : Groups)
	{
		if (Group.Checks.IsEmpty()) return false;
		for (const auto& Check : Group.Checks) if (!Check.IsConfigured()) return false;
	}
	return true;
}

EFOLDVerdict FFOLDRules::Evaluate(const FFOLDRuleContext& Context, TArray<FString>* Trace) const
{
	if (Groups.IsEmpty()) return EFOLDVerdict::Pass;
	if (!IsConfigured()) return EFOLDVerdict::Unresolved;
	bool bResult = Match == EFOLDMatch::All;
	for (const auto& Group : Groups)
	{
		const bool bAll = Group.Match == EFOLDMatch::All;
		bool bPass = bAll;
		for (const auto& Check : Group.Checks)
		{
			const auto Verdict = Check.Test(Context, Trace);
			if (Verdict == EFOLDVerdict::Unresolved) return Verdict;
			const bool bMet = Verdict == EFOLDVerdict::Pass;
			bPass = bAll ? bPass && bMet : bPass || bMet;
		}
		if (Group.bNegate) bPass = !bPass;
		bResult = Match == EFOLDMatch::All ? bResult && bPass : bResult || bPass;
	}
	return bResult ? EFOLDVerdict::Pass : EFOLDVerdict::Fail;
}
