#include "Rules/FOLDRuleScope.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDCampaignSubsystem.h"
#include "Core/Misc/FOLDParty.h"
#include "Dialogue/FOLDDialogueMemory.h"
#include "Engine/GameInstance.h"
#include "Entities/FOLDEntityProvider.h"
#include "GameFramework/Actor.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Story/FOLDJournal.h"
#include "World/FOLDWorldState.h"

namespace
{
	void CaptureCharacter(const UFOLDCharacterInstance* Character, AActor* Avatar, FFOLDRuleActor& Out)
	{
		Out.bPresent = IsValid(Character);
		if (!Out.bPresent) return;

		const auto& Progression = Character->Progression;
		auto Stats = Character->ReadStats();
		Out.Attributes = Stats.Attributes;
		Out.Level = Progression.Level();
		Out.PerkRanks = Progression.PerkRanks;
		for (const auto& Rank : Out.PerkRanks) Out.Perks.AddTag(Rank.Key);
		Out.Skills = MoveTemp(Stats.Skills);
		float Health = Character->Snapshot.Health;
		if (IsValid(Avatar))
		{
			const auto* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Avatar, true);
			if (ASC && ASC->GetSet<UFOLDHealthSet>())
				Health = ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute());
		}
		Out.Health = FMath::FloorToInt(Health);
		if (const auto* Definition = Cast<UFOLDCharacterDefinition>(Character->GetDefinition()))
			Out.Traits = Definition->Traits;
		Character->Inventory->ReadItems(Out);
	}
}

FFOLDRuleScope::FFOLDRuleScope(const UFOLDCharacterInstance* Subject, const UFOLDCharacterInstance* Other)
	: Hero(Subject), NPC(Other)
{
	if (IsValid(Subject))
	{
		Instance = Subject->GetTypedOuter<UGameInstance>();
		SourceActor = Subject->GetRepresentation();
	}
	if (IsValid(Other)) TargetActor = Other->GetRepresentation();
}

FFOLDRuleScope FFOLDRuleScope::ForTarget(const UFOLDCharacterInstance* Subject, AActor* Target)
{
	FFOLDRuleScope Scope(Subject, Cast<UFOLDCharacterInstance>(IFOLDEntityProvider::Find(Target)));
	Scope.TargetActor = Target;
	return Scope;
}

FFOLDRuleScope FFOLDRuleScope::ForActors(AActor* Instigator, AActor* Target)
{
	auto Scope = ForTarget(Cast<UFOLDCharacterInstance>(IFOLDEntityProvider::Find(Instigator)), Target);
	Scope.SourceActor = Instigator;
	if (IsValid(Instigator)) Scope.Instance = Instigator->GetGameInstance();
	return Scope;
}

FFOLDRuleScope FFOLDRuleScope::ForWorld(const FFOLDWorldState& State, const UFOLDCharacterInstance* Subject,
	UGameInstance* Game)
{
	FFOLDRuleScope Scope(Subject);
	Scope.WorldState = &State;
	if (Game) Scope.Instance = Game;
	return Scope;
}

const FFOLDRuleContext& FFOLDRuleScope::Snapshot()
{
	if (!Cached.IsSet())
	{
		Cached.Emplace();
		Capture(Cached.GetValue());
	}
	return Cached.GetValue();
}

bool FFOLDRuleScope::Meets(const FFOLDCondition& Condition)
{
	if (Condition.Rules.Groups.IsEmpty()) return true;
	if (Condition.Sources.IsEmpty()) return Condition.MeetsPrepared(Snapshot());

	// Providers belong to a gate. Never leak parameters into the next option in a menu.
	auto Inputs = Snapshot();
	return Inputs.Collect(Condition.Sources, SourceActor, TargetActor) && Condition.MeetsPrepared(Inputs);
}

void FFOLDRuleScope::Capture(FFOLDRuleContext& Out) const
{
	CaptureCharacter(Hero, SourceActor, Out.Hero);
	CaptureCharacter(NPC, TargetActor, Out.NPC);
	if (Out.Hero.bPresent)
	{
		Out.Experience = Hero->Progression.Experience;
		Out.Advancement = Hero->Progression.Advancement;
		Out.BaseEndurance = Hero->Progression.Attributes.Endurance;
	}
	Out.bHasConversation = false;

	const auto* Simulation = Instance ? Instance->GetSubsystem<UFOLDWorldStateSubsystem>() : nullptr;
	const auto* State = WorldState ? WorldState : (Simulation ? &Simulation->State : nullptr);
	Out.bHasWorld = State != nullptr;
	if (State)
	{
		Out.Facts = State->Facts;
		Out.Minutes = State->Minutes;
		Out.Reputation = State->Reputation;
		Out.Karma = State->Karma;
	}

	const auto* Memory = Instance ? Instance->GetSubsystem<UFOLDDialogueMemory>() : nullptr;
	Out.bHasMemory = Memory != nullptr;
	if (Memory)
	{
		Out.Rewards = Memory->Rewards;
		if (Out.NPC.bPresent) Out.Memory = Memory->Recall(NPC->GetInstanceID());
	}

	const auto* Campaign = Instance ? Instance->GetSubsystem<UFOLDCampaignSubsystem>() : nullptr;
	const auto* Party = Campaign ? Campaign->GetPlayerParty() : nullptr;
	const auto* Registry = Instance ? Instance->GetSubsystem<UFOLDEntitySubsystem>() : nullptr;
	Out.bHasParty = Party && Registry;
	if (Out.bHasParty)
	{
		Out.bNPCInParty = Out.NPC.bPresent && Party->ContainsMember(NPC->GetInstanceID());
		for (FGuid ID : Party->GetMembers())
		{
			const auto* Member = Registry->FindCharacter(ID);
			if (!Member || ID == Party->GetPlayerID()) continue;
			if (auto* Type = Cast<UFOLDCharacterDefinition>(Member->GetDefinition())) Out.Companions.Add(Type);
		}
	}

	const auto* Journal = Instance ? Instance->GetSubsystem<UFOLDJournal>() : nullptr;
	Out.bHasJournal = Journal != nullptr;
	if (Journal)
	{
		for (const auto& Pair : Journal->Entries)
		{
			if (Pair.Value.Definition && !Pair.Value.Definition->bDialogue)
				Out.Quests.Add(Pair.Value.Definition, Pair.Value.Current);
		}
	}
}
