#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FOLDProgressionSettings.h"
#include "Core/FOLDGameplayTags.h"
#include "Dialogue/FOLDDialogueSession.h"
#include "Items/FOLDItem.h"
#include "Misc/AutomationTest.h"
#include "Story/FOLDStoryDefinition.h"
#include "World/FOLDWorldSnapshot.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDDeliveryTest, "FOLD.Settlement.Delivery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDDeliveryTest::RunTest(const FString& Parameters)
{
	const auto* Program = LoadObject<UFOLDDialogueDefinition>(nullptr, TEXT("/Game/Dialogues/DLG_Serum.DLG_Serum"));
	auto* Pack = LoadObject<UFOLDItemDefinition>(nullptr, TEXT("/Game/Items/DA_Serum.DA_Serum"));
	auto* Quest = LoadObject<UFOLDStoryDefinition>(nullptr, TEXT("/Game/Data/Q_Serum.Q_Serum"));
	if (!TestNotNull(TEXT("Dialogue"), Program) || !TestNotNull(TEXT("Item"), Pack)
		|| !TestNotNull(TEXT("Quest"), Quest)) return false;
	const auto* Entry = Program->Nodes.Find(Program->Entry);
	if (!TestTrue(TEXT("Doctor replies"), Entry && Entry->Replies.Num() >= 4)) return false;

	FFOLDRulePlan Plan;
	Plan.State.Advancement = GetDefault<UFOLDProgressionSettings>()->Advancement;
	auto Visit = [&](int32 Index)
	{
		FFOLDDialogueSession Session;
		return Session.Start(*Program, Plan)
			&& Session.Choose(*Program, {Session.ID, Session.Step, Entry->Replies[Index].ID}, Plan);
	};
	TestTrue(TEXT("Start"), Visit(0) && Plan.State.Quests.FindRef(Quest) == Quest->Entry);
	TestFalse(TEXT("Cannot hand over missing medicine"), Visit(1));
	TestTrue(TEXT("No premature reward"), Plan.State.Experience == 0 && Plan.Scheduled.IsEmpty());
	Plan.State.Hero.Items.Add(Pack, 2);
	if (!TestTrue(TEXT("Deliver"), Visit(1))) return false;
	TestFalse(TEXT("Cannot repeat with spare medicine"), Visit(1));
	TestFalse(TEXT("Cannot start again"), Visit(0));
	TestTrue(TEXT("One payment"), Plan.State.Hero.Items.FindRef(Pack) == 1 && Plan.State.Experience == 150
		&& Plan.State.Reputation.FindRef(FOLDTags::Settlers) == 10 && Plan.State.Quests.Contains(Quest)
		&& Plan.State.Quests.FindRef(Quest).IsNone());
	if (!TestEqual(TEXT("One follow-up"), Plan.Scheduled.Num(), 1)) return false;
	// Starting the next conversation replaces Plan, including its scheduled events.
	const auto Event = Plan.Scheduled[0];
	FFOLDWorldState World;
	TestFalse(TEXT("No news yet"), Visit(2));
	if (!TestTrue(TEXT("Schedule recovery"), World.Schedule(Event.Amount, Event.Delayed).IsValid())) return false;
	TestTrue(TEXT("No recovery before one hour"), World.Advance(59) && World.Karma == 0);
	Plan.State.Facts = World.Facts;
	TestFalse(TEXT("No early dialogue branch"), Visit(2));
	TestTrue(TEXT("Recovery at one hour"), World.Advance(1) && World.Karma == 5);
	Plan.State.Facts = World.Facts;
	TestTrue(TEXT("New dialogue branch"), Visit(2));
	return true;
}
#endif
