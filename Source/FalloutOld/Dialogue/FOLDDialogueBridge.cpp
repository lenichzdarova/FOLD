#include "Dialogue/FOLDDialogueBridge.h"

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "Dialogue/FOLDDialogueMemory.h"
#include "Dialogue/FOLDDialogueDefinition.h"
#include "Engine/GameInstance.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Rules/FOLDRuleScope.h"
#include "Story/FOLDJournal.h"
#include "World/FOLDWorldState.h"

bool FFOLDDialogueBridge::Read(AFOLDCharacter* Player, AFOLDCharacter* Target, FFOLDRuleContext& Out)
{
	if (!IsValid(Player) || !IsValid(Target) || Player == Target || Player->Health->bDead || Target->Health->bDead
		|| !UFOLDCharacterFeaturesFragment::HasFeature(*Player, UFOLDDialogueParticipantComponent::StaticClass())
		|| !UFOLDCharacterFeaturesFragment::HasFeature(*Target, UFOLDDialogueParticipantComponent::StaticClass())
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

	auto Scope = FFOLDRuleScope::ForActors(Player, Target);
	Out = Scope.Snapshot();
	Out.bHasConversation = true;
	return Out.Hero.bPresent && Out.NPC.bPresent && Out.Collect(Fragment->Sources, Player, Target);
}

bool FFOLDDialogueBridge::ReadHistory(const FPrimaryAssetId& Dialogue, FFOLDRuleContext& Out)
{
	if (!Dialogue.IsValid() || !Memory || !NPC) return false;
	Conversation = Dialogue;
	Out.ChosenReplies = Memory->RecallReplies(NPC->GetInstanceID(), Dialogue);
	return true;
}

bool FFOLDDialogueBridge::Commit(const FFOLDRuleContext& Before, const FFOLDRulePlan& Plan)
{
	if (!Conversation.IsValid()) return false;
	const auto& After = Plan.State;
	const FGuid TargetID = NPC->GetInstanceID();
	// Reject an invalid recruit/dismiss before committing inventory, rewards or quest state.
	if (Before.bNPCInParty != After.bNPCInParty && !Simulation->CanSetCompanion(NPC, After.bNPCInParty))
		return false;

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
	Simulation->State = MoveTemp(PendingWorld);
	Journal->Entries = MoveTemp(Entries);
	Memory->Rewards = After.Rewards;
	if (After.ChosenReplies.Num() != Before.ChosenReplies.Num())
	{
		auto& History = Memory->History.FindOrAdd(TargetID);
		History.Conversations.FindOrAdd(Conversation).Chosen = After.ChosenReplies;
	}
	if (After.Memory.IsEmpty()) Memory->Encounters.Remove(TargetID);
	else Memory->Encounters.Add(TargetID, After.Memory);
	Journal->RefreshObjectives(*Simulation);
	if (Earned) Hero->CommitExperience(MoveTemp(Progression));
	if (Before.bNPCInParty != After.bNPCInParty)
	{
		if (After.bNPCInParty) Party->AddMember(TargetID);
		else Party->RemoveMember(TargetID);
	}
	return true;
}
