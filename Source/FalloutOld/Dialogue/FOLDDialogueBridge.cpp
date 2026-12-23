#include "Dialogue/FOLDDialogueBridge.h"

#include "Character/FOLDCharacterInstance.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "Dialogue/FOLDDialogueMemory.h"
#include "Dialogue/FOLDDialogueDefinition.h"
#include "Engine/GameInstance.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "AbilitySystemComponent.h"
#include "Story/FOLDJournal.h"

namespace
{
	void ReadActor(AFOLDCharacter& Actor, const UFOLDCharacterInstance& Instance, FFOLDRuleActor& Out)
	{
		Out.Attributes = Instance.Progression.Attributes;
		Out.Level = Instance.Progression.Level();
		Out.Perks = Instance.Progression.Perks;
		Out.Skills = Instance.Progression.Skills;
		Out.Health = FMath::FloorToInt(Actor.GetAbilitySystemComponent()->GetNumericAttribute(
			UFOLDHealthSet::GetCurrentHealthAttribute()));
		if (const auto* Definition = Cast<UFOLDCharacterDefinition>(Instance.GetDefinition()))
			Out.Traits = Definition->Traits;
		Instance.Inventory->ReadItems(Out);
	}
}

bool FFOLDDialogueBridge::Read(AFOLDCharacter* Player, AFOLDCharacter* Target, FFOLDRuleContext& Out)
{
	if (!IsValid(Player) || !IsValid(Target) || Player == Target || Player->Health->bDead || Target->Health->bDead
		|| Player->GetWorld() != Target->GetWorld()) return false;
	auto* GI = Player->GetGameInstance();
	if (!GI) return false;
	Party = UFOLDStatics::GetPlayerParty(Player);
	Memory = GI->GetSubsystem<UFOLDDialogueMemory>();
	Simulation = GI->GetSubsystem<UFOLDWorldStateSubsystem>();
	Journal = GI->GetSubsystem<UFOLDJournal>();
	auto* Registry = GI->GetSubsystem<UFOLDEntitySubsystem>();
	Hero = Player->CharacterExtension->GetCharacterInstance();
	NPC = Target->CharacterExtension->GetCharacterInstance();
	if (!Party || !Memory || !Simulation || !Journal || !Registry || !Registry->Owns(Hero) || !Registry->Owns(NPC)
		|| !Party->ContainsMember(Hero->GetInstanceID())) return false;

	const auto* Definition = NPC->GetDefinition();
	const auto* Fragment = Definition ? Cast<UFOLDDialogueFragment>(
		Definition->FindFragment(UFOLDDialogueFragment::StaticClass())) : nullptr;
	if (!Fragment) return false;

	Out = {};
	if (!Out.Collect(Fragment->Sources, Player, Target)) return false;

	ReadActor(*Player, *Hero, Out.Hero);
	ReadActor(*Target, *NPC, Out.NPC);
	Out.Experience = Hero->Progression.Experience;
	Out.bNPCInParty = Party->ContainsMember(NPC->GetInstanceID());
	Out.Facts = Simulation->State.Facts;
	Out.Minutes = Simulation->State.Minutes;
	Out.Reputation = Simulation->State.Reputation;
	Out.Memory = Memory->Recall(NPC->GetInstanceID());
	Out.Rewards = Memory->Rewards;
	for (FGuid ID : Party->GetMembers())
	{
		auto* Member = Registry->FindCharacter(ID);
		if (!Member || Member == Hero) continue;
		if (auto* Type = Cast<UFOLDCharacterDefinition>(Member->GetDefinition())) Out.Companions.Add(Type);
	}
	for (const auto& Pair : Journal->Entries)
	{
		if (Pair.Value.Definition && !Pair.Value.Definition->bDialogue)
			Out.Quests.Add(Pair.Value.Definition, Pair.Value.Current);
	}
	return true;
}

bool FFOLDDialogueBridge::Commit(const FFOLDRuleContext& Before, const FFOLDRulePlan& Plan)
{
	const auto& After = Plan.State;
	const FGuid TargetID = NPC->GetInstanceID();
	const auto Members = Party->GetMembers();
	if (Before.bNPCInParty && !After.bNPCInParty && !Members.IsEmpty() && Members[0] == TargetID) return false;

	auto Progression = Hero->Progression;
	const int32 Earned = After.Experience - Before.Experience;
	if (Earned && !Progression.GainExperience(Earned)) return false;
	auto PendingWorld = Simulation->State;
	PendingWorld.Facts = After.Facts;
	PendingWorld.Reputation = After.Reputation;
	for (const auto& Change : Plan.Scheduled)
	{
		if (!PendingWorld.Schedule(Change.Amount, Change.Delayed).IsValid()) return false;
	}

	auto Entries = Journal->Entries;
	for (const auto& Quest : After.Quests)
	{
		if (!IsValid(Quest.Key)) return false;
		const auto ID = Quest.Key->GetPrimaryAssetId();
		if (!ID.IsValid()) return false;
		auto& Entry = Entries.FindOrAdd(ID);
		if (Entry.Definition && Entry.Definition != Quest.Key) return false;
		Entry.Definition = Quest.Key;
		Entry.Current = Quest.Value;
	}

	if (!Hero->Inventory->ApplyItems(Before.Hero, After.Hero)) return false;
	// Everything after the inventory transaction is infallible. Party delegates run last.
	Hero->Progression = MoveTemp(Progression);
	Simulation->State = MoveTemp(PendingWorld);
	Journal->Entries = MoveTemp(Entries);
	Memory->Rewards = After.Rewards;
	if (After.Memory.IsEmpty()) Memory->Encounters.Remove(TargetID);
	else Memory->Encounters.Add(TargetID, After.Memory);
	if (Before.bNPCInParty != After.bNPCInParty)
	{
		if (After.bNPCInParty) Party->AddMember(TargetID);
		else Party->RemoveMember(TargetID);
	}
	return true;
}
