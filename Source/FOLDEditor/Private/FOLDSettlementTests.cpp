#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FOLDProgressionSettings.h"
#include "Core/FOLDGameplayTags.h"
#include "Dialogue/FOLDDialogueSession.h"
#include "Items/FOLDItem.h"
#include "Misc/AutomationTest.h"
#include "Story/FOLDStoryDefinition.h"
#include "World/FOLDWorldSnapshot.h"
#include "SaveGame/FOLDSaveGame.h"
#include "FOLDSerumHistory.h"
#include "Core/FOLDGameData.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItemFragments.h"
#include "Story/FOLDJournal.h"
#include "World/FOLDCommunity.h"
#include "World/FOLDWorldObjects.h"
#include "World/FOLDWorldState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDDeliveryTest, "FOLD.Settlement.Delivery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDDeliveryTest::RunTest(const FString& Parameters)
{
	const auto* Program = LoadObject<UFOLDDialogueDefinition>(nullptr, TEXT("/Game/Dialogues/DLG_Serum.DLG_Serum"));
	auto* Pack = LoadObject<UFOLDItemDefinition>(nullptr, TEXT("/Game/Items/DA_Serum.DA_Serum"));
	auto* Quest = LoadObject<UFOLDStoryDefinition>(nullptr, TEXT("/Game/Data/Q_Serum.Q_Serum"));
	if (!TestNotNull(TEXT("Dialogue"), Program) || !TestNotNull(TEXT("Item"), Pack)
		|| !TestNotNull(TEXT("Quest"), Quest)) return false;
	using namespace FOLDNightShift;
	FFOLDRulePlan Plan;
	Plan.State.Advancement = GetDefault<UFOLDProgressionSettings>()->Advancement;
	auto Visit = [&](FGuid Reply)
	{
		FFOLDDialogueSession Session;
		if (!Session.Start(*Program, Plan)) return false;
		if (Reply == AcceptID && !Session.Choose(*Program, {Session.ID, Session.Step,
			FGuid(0xf01d0065, 0xd0c70001, 0x927c441a, 0xb9ed02a3)}, Plan)) return false;
		return Session.Choose(*Program, {Session.ID, Session.Step, Reply}, Plan);
	};
	TestTrue(TEXT("Start"), Visit(AcceptID) && Plan.State.Quests.FindRef(Quest) == Quest->Entry);
	TestFalse(TEXT("Cannot hand over missing medicine"), Visit(DeliveryID));
	TestTrue(TEXT("No premature reward"), Plan.State.Experience == 0 && Plan.Scheduled.IsEmpty());
	FFOLDDialogueSession Meeting;
	Plan.State.Hero.Items.Add(Pack, 1);
	if (!TestTrue(TEXT("Offer with medicine"), Meeting.Start(*Program, Plan))) return false;
	const FFOLDChoiceToken Token{Meeting.ID, Meeting.Step, DeliveryID};
	Plan.State.Hero.Items.Remove(Pack);
	TestFalse(TEXT("Lost medicine between display and click"), Meeting.Choose(*Program, Token, Plan));
	TestTrue(TEXT("Atomic rejection"), !Plan.State.Rewards.HasTagExact(FOLDTags::SupplyDelivery)
		&& Plan.State.Quests.FindRef(Quest) == Quest->Entry && Plan.State.Experience == 0
		&& Plan.State.Reputation.IsEmpty() && Plan.Scheduled.IsEmpty());
	Plan.State.Hero.Items.Add(Pack, 2);
	if (!TestTrue(TEXT("Deliver"), Meeting.Choose(*Program, Token, Plan))) return false;
	TestFalse(TEXT("Double click"), Meeting.Choose(*Program, Token, Plan));
	TestFalse(TEXT("Cannot repeat with spare medicine"), Visit(DeliveryID));
	TestFalse(TEXT("Cannot start again"), Visit(AcceptID));
	TestTrue(TEXT("One payment"), Plan.State.Hero.Items.FindRef(Pack) == 1 && Plan.State.Experience == 150
		&& Plan.State.Reputation.FindRef(FOLDTags::Settlers) == 10 && Plan.State.Quests.Contains(Quest)
		&& Plan.State.Quests.FindRef(Quest).IsNone());
	if (!TestEqual(TEXT("One follow-up"), Plan.Scheduled.Num(), 1)) return false;
	// Starting the next conversation replaces Plan, including its scheduled events.
	const auto Event = Plan.Scheduled[0];
	FFOLDWorldState World;
	World.Minutes = 457;
	World.Karma = -15;
	World.Reputation.Add(FOLDTags::Settlers, -15);
	FFOLDConsequence Goodwill;
	Goodwill.Faction = FOLDTags::Settlers;
	Goodwill.ReputationDelta = Plan.State.Reputation.FindRef(FOLDTags::Settlers);
	TestTrue(TEXT("Mixed route reputation"), World.Apply(Goodwill) && World.Reputation.FindRef(FOLDTags::Settlers) == -5);
	auto Reload = [&]()
	{
		auto* Save = NewObject<UFOLDSaveGame>();
		Save->Simulation = World;
		Save->DialogueRewards = Plan.State.Rewards;
		TArray<uint8> Bytes;
		auto* Loaded = UFOLDSaveGame::Encode(Save, Bytes) ? UFOLDSaveGame::Decode(Bytes) : nullptr;
		if (!Loaded || !Loaded->DialogueRewards.HasTagExact(FOLDTags::SupplyDelivery)) return false;
		World = Loaded->Simulation;
		return World.IsValid();
	};
	TestFalse(TEXT("No news yet"), Visit(NewsID));
	if (!TestTrue(TEXT("Schedule recovery"), World.Schedule(Event.Amount, Event.Delayed).IsValid())) return false;
	TestTrue(TEXT("No recovery before one hour"), World.Advance(59) && World.Karma == -15 && Reload()
		&& World.Events.Num() == 1 && World.Events[0].Due == 517);
	Plan.State.Facts = World.Facts;
	TestFalse(TEXT("No early dialogue branch"), Visit(NewsID));
	auto Jump = World;
	TestTrue(TEXT("Six hour wait crosses the deadline once"), Jump.Advance(360) && Jump.Karma == -10 && Jump.Events.IsEmpty());
	TestTrue(TEXT("Recovery at one hour"), World.Advance(1) && World.Karma == -10 && World.Events.IsEmpty());
	Plan.State.Facts = World.Facts;
	TestTrue(TEXT("New dialogue branch"), Visit(NewsID));
	TestTrue(TEXT("T+61 after reload"), Reload() && World.Advance(1) && World.Karma == -10
		&& Reload() && World.Advance(360) && World.Events.IsEmpty() && World.Karma == -10);
	TestFalse(TEXT("Cannot give a second dose after recovery"), Visit(DeliveryID));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDNightShiftTopicsTest, "FOLD.Settlement.Topics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDNightShiftTopicsTest::RunTest(const FString& Parameters)
{
	auto* Program = LoadObject<UFOLDDialogueDefinition>(nullptr, TEXT("/Game/Dialogues/DLG_Serum.DLG_Serum"));
	auto* Quest = LoadObject<UFOLDStoryDefinition>(nullptr, TEXT("/Game/Data/Q_Serum.Q_Serum"));
	if (!TestTrue(TEXT("Production program with editor graph"), Program && Program->EditorGraph && Quest)) return false;
	FFOLDRulePlan Plan;
	FFOLDDialogueSession Session;
	auto Start = [&]() { return Session.Start(*Program, Plan); };
	auto Pick = [&](int32 Index)
	{
		const auto View = Session.Describe(*Program, Plan.State);
		return View.Responses.IsValidIndex(Index) && View.Responses[Index].bEnabled
			&& Session.Choose(*Program, View.Responses[Index].Token, Plan);
	};
	if (!TestTrue(TEXT("Circumstances and offer"), Start() && Pick(0) && Pick(0))) return false;
	const auto Offer = Session.Current;
	const auto Choices = Session.Describe(*Program, Plan.State);
	if (!TestEqual(TEXT("Nine offer keys"), Choices.Responses.Num(), 9)) return false;
	if (!TestTrue(TEXT("Questions, patients, worst case, family"), Pick(1) && Pick(0) && Pick(0)
		&& Pick(0) && Session.Returns.Num() == 4 && Plan.State.Quests.IsEmpty())) return false;
	const auto Stack = Session.Returns;
	for (int32 I = 3; I >= 0; --I)
	{
		if (!TestTrue(TEXT("Resume exact caller"), Pick(I == 3 ? 0 : I == 0 ? 4 : 1)
			&& Session.Current == Stack[I] && Session.Returns.Num() == I)) return false;
	}
	TestFalse(TEXT("Reject a stale offer"), Session.Choose(*Program, Choices.Responses[0].Token, Plan));
	if (!TestTrue(TEXT("Direct depot question"), Pick(3))) return false;
	const auto Depot = Session.Current;
	if (!TestTrue(TEXT("Source list"), Pick(0) && Session.Current == Offer && Pick(2))) return false;
	const auto Sources = Session.Current;
	if (!TestTrue(TEXT("Same depot with another caller, then merchant"), Pick(0) && Session.Current == Depot
		&& Pick(0) && Session.Current == Sources && Pick(1) && Pick(0) && Pick(2) && Session.Current == Offer)) return false;
	if (!TestTrue(TEXT("Defer"), Pick(6) && Pick(0) && Start())) return false;
	const auto Deferred = Session.Current;
	if (!TestTrue(TEXT("Decline and return"), Pick(0) && Pick(7) && Pick(0) && Start()
		&& Session.Current != Deferred && Plan.State.Quests.IsEmpty())) return false;
	if (!TestTrue(TEXT("Reconsider"), Pick(0) && Pick(5))) return false;
	const auto Decision = Session.Current;
	TestTrue(TEXT("Ask again before consent"), Pick(1) && Pick(4) && Session.Current == Decision
		&& Plan.State.Quests.IsEmpty() && Pick(0) && Plan.State.Quests.FindRef(Quest) == Quest->Entry);

	Plan = {};
	Plan.State.Hero.Attributes.Intelligence = 2;
	TestTrue(TEXT("Simple path"), Start() && Pick(2) && Pick(0) && Plan.State.Quests.Contains(Quest));
	Plan = {};
	Plan.State.Hero.Attributes.Intelligence = 6;
	TestTrue(TEXT("Optional observation"), Start() && Pick(1) && Pick(1) && Pick(4) && Pick(0)
		&& Session.Returns.Num() == 1 && Plan.State.Quests.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDNightShiftAccessTest, "FOLD.Settlement.Access",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDNightShiftAccessTest::RunTest(const FString& Parameters)
{
	auto* Data = LoadObject<UFOLDGameData>(nullptr, TEXT("/Game/Core/DA_FOLDGameData.DA_FOLDGameData"));
	auto* Map = Data ? Data->NewGameMap.LoadSynchronous() : nullptr;
	auto* Quest = LoadObject<UFOLDStoryDefinition>(nullptr, TEXT("/Game/Data/Q_Serum.Q_Serum"));
	if (!TestTrue(TEXT("Startup map, draft and quest"), Map && Map->PersistentLevel && Data->NewGameHero
		&& Data->NewGameHero->CreationBudget() == 40 && Quest && Quest->IsPlayable())) return false;
	const UFOLDDialogueDefinition* Watch = nullptr;
	const UFOLDKeyFragment* Access = nullptr;
	const AFOLDGate* Door = nullptr;
	bool bDoctor = false, bHero = false, bShop = false;
	for (const auto& Entry : Map->PersistentLevel->Actors)
	{
		if (const auto* Gate = Cast<AFOLDGate>(Entry))
		{
			if (Gate->Key && Gate->BypassSkill.IsValid() && Gate->Difficulty == 35)
			{
				Door = Gate;
				Access = Cast<UFOLDKeyFragment>(Gate->Key->FindFragment(UFOLDKeyFragment::StaticClass()));
			}
		}
		const auto* Person = Cast<AFOLDCharacter>(Entry);
		auto* Type = Person ? Person->Template.LoadSynchronous() : nullptr;
		if (!Type) continue;
		bHero |= Type == Data->NewGameHero;
		const auto* Resident = Cast<UFOLDCommunityFragment>(Type->FindFragment(UFOLDCommunityFragment::StaticClass()));
		if (!Resident) continue;
		if (Resident->bMerchant)
		{
			const auto* Before = Resident->Shift(1079);
			const auto* After = Resident->Shift(1080);
			bShop = Before && Before->bTrading && After && !After->bTrading;
		}
		const auto* Talks = Cast<UFOLDDialogueFragment>(Type->FindFragment(UFOLDDialogueFragment::StaticClass()));
		if (!Talks || Talks->Offers.IsEmpty() || !Talks->Offers[0].Dialogue) continue;
		if (Resident->bGuard) Watch = Talks->Offers[0].Dialogue;
		if (Resident->bRecruitable) bDoctor = Talks->Offers[0].Dialogue->GetName() == TEXT("DLG_Serum");
	}
	if (!TestTrue(TEXT("Actual gate, residents and operating hours"), Access && Access->Permission.IsValid()
		&& bHero && bDoctor && bShop && Watch && Watch->GetName() == TEXT("DLG_Warden"))) return false;
	FFOLDRulePlan Plan;
	Plan.State.Advancement = GetDefault<UFOLDProgressionSettings>()->Advancement;
	Plan.State.Quests.Add(Quest, Quest->Entry);
	auto* Game = NewObject<UGameInstance>();
	auto* Registry = NewObject<UFOLDEntitySubsystem>(Game);
	auto* State = NewObject<UFOLDWorldStateSubsystem>(Game);
	auto* Hero = Registry->ResolveCharacter(FGuid::NewGuid(), Data->NewGameHero);
	if (!TestTrue(TEXT("Player and lock"), Door && Hero)) return false;
	Hero->Progression.Skills.Add(Door->BypassSkill, 34);
	TestFalse(TEXT("34 without key"), Door->CanUnlock(*Hero, State));
	Hero->Progression.Skills.Add(Door->BypassSkill, 35);
	TestTrue(TEXT("35 without key"), Door->CanUnlock(*Hero, State));
	Hero->Progression.Skills.Add(Door->BypassSkill, 34);
	TestTrue(TEXT("34 with key"), Hero->AddItem(Registry->CreateItem(Door->Key))
		&& Door->CanUnlock(*Hero, State) && Hero->ConsumeItems(Door->Key, 1));
	TestFalse(TEXT("No key or permit"), Door->CanUnlock(*Hero, State));
	const auto Speech = FGameplayTag::RequestGameplayTag(TEXT("Character.Skills.Passive.Speech"));
	auto Try = [&](int32 Rank)
	{
		Plan.State.Hero.Skills.Add(Speech, Rank);
		FFOLDDialogueSession Session;
		if (!Session.Start(*Watch, Plan)) return false;
		const auto Answers = Session.Describe(*Watch, Plan.State).Responses;
		return !Answers.IsEmpty() && Session.Choose(*Watch, Answers[0].Token, Plan);
	};
	TestTrue(TEXT("Speech 34 keeps other routes"), Try(34) && !Plan.State.Facts.HasTagExact(Access->Permission)
		&& Plan.State.Experience == 0 && Plan.State.Hero.Items.IsEmpty());
	TestTrue(TEXT("Speech 35 grants permission"), Try(35) && Plan.State.Facts.HasTagExact(Access->Permission)
		&& Plan.State.Experience == 75);
	auto* Save = NewObject<UFOLDSaveGame>();
	Save->Simulation.Facts = Plan.State.Facts;
	TArray<uint8> Bytes;
	auto* Reloaded = UFOLDSaveGame::Encode(Save, Bytes) ? UFOLDSaveGame::Decode(Bytes) : nullptr;
	if (!TestNotNull(TEXT("Saved permit"), Reloaded)) return false;
	State->RestoreSave(*Reloaded);
	TestTrue(TEXT("Speech permission opens same lock after reload"), Door->CanUnlock(*Hero, State));
	Plan.State.Facts = Reloaded->Simulation.Facts;
	TestTrue(TEXT("Remember promise without paying twice"), Try(35) && Plan.State.Experience == 75);
	auto Greeting = [&]()
	{
		FFOLDDialogueSession Session;
		return Session.Start(*Watch, Plan) ? Session.Current : FGuid();
	};
	const auto Promised = Greeting();
	Plan.State.Karma -= 15;
	TestTrue(TEXT("Unwitnessed theft cannot change greeting"), Greeting() == Promised);
	Plan.State.Facts.AddTag(FGameplayTag::RequestGameplayTag(TEXT("World.Settlement.TheftReported")));
	Plan.State.Reputation.Add(FOLDTags::Settlers, -15);
	const auto Reported = Greeting();
	TestTrue(TEXT("Hostile witness report"), Reported.IsValid() && Reported != Promised);
	Plan.State.Reputation.Add(FOLDTags::Settlers, -5);
	Plan.State.Rewards.AddTag(FOLDTags::SupplyDelivery);
	const auto Mixed = Greeting();
	TestTrue(TEXT("Goodwill does not erase the theft"), Mixed.IsValid() && Mixed != Promised && Mixed != Reported);
	State->RestoreSave(*NewObject<UFOLDSaveGame>());
	TestFalse(TEXT("Fresh campaign without permission"), Door->CanUnlock(*Hero, State));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDNightShiftRecipientTest, "FOLD.Settlement.Recipient",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDNightShiftRecipientTest::RunTest(const FString& Parameters)
{
	auto* Quest = LoadObject<UFOLDStoryDefinition>(nullptr, TEXT("/Game/Data/Q_Serum.Q_Serum"));
	auto* Pack = LoadObject<UFOLDItemDefinition>(nullptr, TEXT("/Game/Items/DA_Serum.DA_Serum"));
	auto* Watch = LoadObject<UFOLDDialogueDefinition>(nullptr, TEXT("/Game/Dialogues/DLG_Warden.DLG_Warden"));
	if (!TestTrue(TEXT("Backup content"), Quest && Pack && Watch)) return false;
	auto* Game = NewObject<UGameInstance>();
	auto* Journal = NewObject<UFOLDJournal>(Game);
	auto* State = NewObject<UFOLDWorldStateSubsystem>(Game);
	if (!TestTrue(TEXT("Start"), Journal->Start(Quest))) return false;
	auto& Entry = Journal->Entries.FindChecked(Quest->GetPrimaryAssetId());
	Journal->RefreshObjectives(*State);
	TestEqual(TEXT("Absence is temporary"), Entry.Current, Quest->Entry);
	FFOLDConsequence Loss;
	Loss.Add.AddTag(FGameplayTag::RequestGameplayTag(TEXT("World.Settlement.DoctorLost")));
	State->Apply(Loss);
	Journal->RefreshObjectives(*State);
	TestEqual(TEXT("Redirect to warden"), Entry.Current, FName(TEXT("FindWarden")));
	FFOLDRulePlan Plan;
	Plan.State.Quests.Add(Quest, Entry.Current);
	Plan.State.Advancement = GetDefault<UFOLDProgressionSettings>()->Advancement;
	Plan.State.Hero.Items.Add(Pack, 2);
	FFOLDDialogueSession Session;
	if (!TestTrue(TEXT("Warden available"), Session.Start(*Watch, Plan))) return false;
	const auto View = Session.Describe(*Watch, Plan.State);
	if (!TestTrue(TEXT("Backup delivery"), !View.Responses.IsEmpty()
		&& Session.Choose(*Watch, View.Responses[0].Token, Plan))) return false;
	TestTrue(TEXT("Same reward, only one dose"), Plan.State.Hero.Items.FindRef(Pack) == 1
		&& Plan.State.Experience == 150 && Plan.State.Reputation.FindRef(FOLDTags::Settlers) == 10
		&& Plan.State.Rewards.HasTagExact(FOLDTags::SupplyDelivery) && Plan.Scheduled.Num() == 1);
	FFOLDConsequence Crime;
	Crime.Faction = FOLDTags::Settlers;
	Crime.ReputationDelta = -15;
	State->Apply(Crime);
	Journal->RefreshObjectives(*State);
	TestEqual(TEXT("Hostile guard"), Entry.Current, FName(TEXT("NoRecipient")));
	Plan.State.Quests.Add(Quest, Entry.Current);
	FFOLDChanges Invalid;
	auto& Complete = Invalid.Actions.AddDefaulted_GetRef();
	Complete.Kind = EFOLDChange::CompleteQuest;
	Complete.Quest = Quest;
	TestFalse(TEXT("Cannot complete failed objective"), Plan.Apply(Invalid));
	auto* Dead = NewObject<UFOLDWorldStateSubsystem>(Game);
	Loss.Add.AddTag(FGameplayTag::RequestGameplayTag(TEXT("World.Settlement.WardenLost")));
	Dead->Apply(Loss);
	Entry.Current = Quest->Entry;
	Journal->RefreshObjectives(*Dead);
	TestEqual(TEXT("Both recipients lost in either order"), Entry.Current, FName(TEXT("NoRecipient")));
	Entry.Current = NAME_None;
	Journal->RefreshObjectives(*State);
	TestTrue(TEXT("Completed quest remains completed after loss"), Entry.Current.IsNone());
	return true;
}
#endif
