#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Core/FOLDGameplayTags.h"
#include "Dialogue/FOLDDialogueSession.h"
#include "Items/FOLDItem.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDRulesTest, "FOLD.Rules.Inputs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDRulesTest::RunTest(const FString& Parameters)
{
	FFOLDRuleContext Inputs;
	FFOLDRules Rules;
	TestTrue(TEXT("No restrictions"), Rules.Meets(Inputs));
	auto& Group = Rules.Groups.AddDefaulted_GetRef();
	Group.bNegate = true;
	auto& Predicate = Group.Checks.AddDefaulted_GetRef();
	Predicate.Source = EFOLDValue::Parameter;
	Predicate.Tag = FOLDTags::Use;
	TestTrue(TEXT("Missing input survives NOT"), Rules.Evaluate(Inputs) == EFOLDVerdict::Unresolved);
	Inputs.Parameters.Add(FOLDTags::Use, 0);
	TestTrue(TEXT("Zero is a value"), Rules.Meets(Inputs));
	Inputs.Parameters.Add(FOLDTags::Use, 1);
	TestFalse(TEXT("Inclusive boundary"), Rules.Meets(Inputs));

	Group.bNegate = false;
	auto& Second = Group.Checks.AddDefaulted_GetRef();
	Second.Source = EFOLDValue::Intelligence;
	Second.bUseNPC = true;
	Second.Threshold = 6;
	Inputs.NPC.Attributes.Intelligence = 5;
	TestFalse(TEXT("All"), Rules.Meets(Inputs));
	Group.Match = EFOLDMatch::Any;
	TestTrue(TEXT("Any"), Rules.Meets(Inputs));
	Second.Source = EFOLDValue::Custom;
	TestFalse(TEXT("Missing custom query cannot be masked"), Rules.Meets(Inputs));
	TestFalse(TEXT("Invalid provider"), Inputs.Collect({ nullptr }, nullptr, nullptr));
	TestTrue(TEXT("Input collection is atomic"), Inputs.Parameters.FindRef(FOLDTags::Use) == 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDEffectsTest, "FOLD.Rules.Transaction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDEffectsTest::RunTest(const FString& Parameters)
{
	auto* Item = NewObject<UFOLDItemDefinition>();
	Item->MaxStackSize = 10;
	FFOLDRulePlan Plan;
	Plan.State.Hero.Items.Add(Item, 3);
	FFOLDChanges Batch;
	Batch.OncePerCampaign = FOLDTags::Use;
	auto& Remember = Batch.Actions.AddDefaulted_GetRef();
	Remember.Kind = EFOLDChange::Remember;
	Remember.Tag = FOLDTags::Inspect;
	FFOLDRuleChange Cost;
	Cost.Kind = EFOLDChange::TakeItem;
	Cost.Item = Item;
	Cost.Amount = 2;
	Batch.Actions.Add(Cost);
	Batch.Actions.Add(Cost);
	TestFalse(TEXT("Aggregate cost too high"), Plan.Apply(Batch));
	TestTrue(TEXT("No partial writes"), Plan.State.Memory.IsEmpty() && Plan.State.Rewards.IsEmpty()
		&& Plan.State.Hero.Items.FindRef(Item) == 3);
	Plan.State.Hero.Items.Add(Item, 5);
	TestTrue(TEXT("Apply and replay"), Plan.Apply(Batch) && Plan.Apply(Batch));
	TestTrue(TEXT("Charge once"), Plan.State.Memory.HasTagExact(FOLDTags::Inspect)
		&& Plan.State.Hero.Items.FindRef(Item) == 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDConversationTest, "FOLD.Dialogue.Session",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDConversationTest::RunTest(const FString& Parameters)
{
	auto* Asset = NewObject<UFOLDDialogueDefinition>();
	const auto Start = Asset->Entry = FGuid::NewGuid();
	const auto Call = FGuid::NewGuid();
	const auto Back = FGuid::NewGuid();
	const auto Check = FGuid::NewGuid();
	const auto End = FGuid::NewGuid();
	auto& Nodes = Asset->Nodes;
	auto& First = Nodes.Add(Start);
	First.Text = FText::FromString(TEXT("A"));
	auto& Reply = First.Replies.AddDefaulted_GetRef();
	Reply.ID = FGuid::NewGuid();
	Reply.Text = FText::FromString(TEXT("B"));
	Reply.Next = Call;
	Reply.Available.Groups.AddDefaulted_GetRef().Checks.AddDefaulted_GetRef().Threshold = 4;
	Reply.Effects.Actions.AddDefaulted_GetRef().Kind = EFOLDChange::Experience;
	Nodes.Add(Call).Kind = EFOLDDialogueKind::Call;
	Nodes[Call].Next = Back;
	Nodes[Call].Alternate = Check;
	Nodes.Add(Back).Kind = EFOLDDialogueKind::Return;
	Nodes.Add(Check).Kind = EFOLDDialogueKind::Check;
	Nodes[Check].Chance.Source = EFOLDValue::Parameter;
	Nodes[Check].Chance.Tag = FOLDTags::Use;
	Nodes[Check].Next = End;
	Nodes[Check].Alternate = Start;
	Nodes.Add(End).Kind = EFOLDDialogueKind::End;

	TArray<FString> Errors, Warnings;
	TestTrue(TEXT("Valid loop through user input"), Asset->Validate(Errors, Warnings));
	FFOLDDialogueSession Session;
	FFOLDRulePlan Plan;
	if (!TestTrue(TEXT("Start"), Session.Start(*Asset, Plan))) return false;
	const auto View = Session.Describe(*Asset, Plan.State);
	if (!TestTrue(TEXT("Answer"), View.Responses.Num() == 1)) return false;
	const auto Token = View.Responses[0].Token;
	TestFalse(TEXT("Missing chance cancels transition"), Session.Choose(*Asset, Token, Plan, 50));
	TestTrue(TEXT("No partial XP or stack"), Plan.State.Experience == 0 && Session.Returns.IsEmpty());
	Plan.State.Parameters.Add(FOLDTags::Use, 50);
	Plan.State.Hero.Attributes.Intelligence = 3;
	TestFalse(TEXT("Recheck eligibility"), Session.Choose(*Asset, Token, Plan, 50));
	Plan.State.Hero.Attributes.Intelligence = 4;
	TestTrue(TEXT("Failure returns to speech"), Session.Choose(*Asset, Token, Plan, 51) && Session.Current == Start);
	TestFalse(TEXT("Reject stale input"), Session.Choose(*Asset, Token, Plan, 50));
	const auto Next = Session.Describe(*Asset, Plan.State);
	if (!TestTrue(TEXT("Can retry"), Next.Responses.Num() == 1)) return false;
	TestTrue(TEXT("Inclusive chance"), Session.Choose(*Asset, Next.Responses[0].Token, Plan, 50)
		&& Session.bFinished && Plan.State.Experience == 2 && Session.Returns.IsEmpty());

	Nodes[Check].Alternate = Check;
	TestFalse(TEXT("Automatic cycle"), Asset->Validate(Errors, Warnings));
	Nodes[Check].Alternate = {};
	TestFalse(TEXT("Dangling output"), Asset->Validate(Errors, Warnings));
	return true;
}
#endif
