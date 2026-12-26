#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Core/FOLDGameplayTags.h"
#include "Dialogue/FOLDDialogueSession.h"
#include "Items/FOLDItem.h"
#include "Story/FOLDStoryDefinition.h"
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
	TestTrue(TEXT("No partial XP, history or stack"), Plan.State.Experience == 0 && Plan.State.ChosenReplies.IsEmpty() && Session.Returns.IsEmpty());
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDDialogueFlowTest, "FOLD.Dialogue.Flow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDDialogueFlowTest::RunTest(const FString& Parameters)
{
	auto* Asset = NewObject<UFOLDDialogueDefinition>();
	const auto Call = Asset->Entry = FGuid::NewGuid();
	const auto Sub = FGuid::NewGuid();
	const auto NextCall = FGuid::NewGuid();
	const auto End = FGuid::NewGuid();
	auto& Nodes = Asset->Nodes;
	Nodes.Add(Call).Kind = EFOLDDialogueKind::Call;
	Nodes.Add(NextCall).Kind = EFOLDDialogueKind::Call;
	Nodes.Add(Sub).Kind = EFOLDDialogueKind::Return;
	Nodes.Add(End).Kind = EFOLDDialogueKind::End;
	Nodes[Call].Next = Nodes[NextCall].Next = Sub;
	Nodes[Call].Alternate = NextCall;
	Nodes[NextCall].Alternate = End;
	TArray<FString> Errors, Warnings;
	TestTrue(TEXT("Shared subroutine with two continuations"), Asset->Validate(Errors, Warnings) && Warnings.IsEmpty());
	Nodes[NextCall].Alternate = Call;
	TestFalse(TEXT("Cycle through returns"), Asset->Validate(Errors, Warnings));
	Nodes[NextCall].Alternate = End;
	Nodes[Sub].Kind = EFOLDDialogueKind::End;
	TestTrue(TEXT("Callee may end directly"), Asset->Validate(Errors, Warnings));
	TestTrue(TEXT("Unreturned continuation is unreachable"), Warnings.Num() == 2);
	Nodes[Sub].Kind = EFOLDDialogueKind::Return;
	Nodes[Call].Alternate = Sub;
	TestFalse(TEXT("Second return underflows"), Asset->Validate(Errors, Warnings));
	Nodes[Call].Next = Call;
	Nodes[Call].Alternate = End;
	TestFalse(TEXT("Recursive depth bound"), Asset->Validate(Errors, Warnings));

	Nodes.Reset();
	Nodes.Add(Call).Kind = EFOLDDialogueKind::Check;
	Nodes[Call].Next = Sub;
	Nodes[Call].Alternate = End;
	Nodes.Add(End).Kind = EFOLDDialogueKind::End;
	auto& Trapped = Nodes.Add(Sub);
	Trapped.Text = FText::FromString(TEXT("Loop"));
	auto& Loop = Trapped.Replies.AddDefaulted_GetRef();
	Loop.ID = FGuid::NewGuid();
	Loop.Text = Trapped.Text;
	Loop.Next = Sub;
	TestTrue(TEXT("Side branch with no path to End warns"), Asset->Validate(Errors, Warnings)
		&& Warnings.Num() == 1 && Warnings[0].Contains(Sub.ToString().Left(8)));

	Nodes.Reset();
	Nodes.Add(End).Kind = EFOLDDialogueKind::End;
	Asset->Entry = End;
	auto PrependEffect = [&]()
	{
		const auto ID = FGuid::NewGuid();
		auto& Node = Nodes.Add(ID);
		Node.Kind = EFOLDDialogueKind::Effect;
		Node.Next = Asset->Entry;
		Asset->Entry = ID;
	};
	for (int32 Index = 1; Index < FOLDDialogue::MaxTransitionNodes; ++Index) PrependEffect();
	TestTrue(TEXT("Exactly the runtime hop budget"), Asset->Validate(Errors, Warnings));
	PrependEffect();
	TestFalse(TEXT("Long automatic chain"), Asset->Validate(Errors, Warnings));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDDialogueResponsesTest, "FOLD.Dialogue.Responses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDDialogueResponsesTest::RunTest(const FString& Parameters)
{
	auto* Asset = NewObject<UFOLDDialogueDefinition>();
	const auto Speech = Asset->Entry = FGuid::NewGuid();
	const auto End = FGuid::NewGuid();
	Asset->Nodes.Add(End).Kind = EFOLDDialogueKind::End;
	auto& Node = Asset->Nodes.Add(Speech);
	Node.Text = FText::FromString(TEXT("Questions?"));
	auto& First = Node.Replies.AddDefaulted_GetRef();
	First.ID = FGuid::NewGuid();
	First.Next = Speech;
	First.Text = FText::FromString(TEXT("Ask"));
	First.Repeat = EFOLDReplyRepeat::Hide;
	auto& Skill = First.Available.Groups.AddDefaulted_GetRef().Checks.AddDefaulted_GetRef();
	Skill.Source = EFOLDValue::Skill;
	Skill.Tag = FOLDTags::Use;
	Skill.Threshold = 50;
	auto& Reward = First.Effects.Actions.AddDefaulted_GetRef();
	Reward.Kind = EFOLDChange::Experience;
	const FGuid Ask = First.ID;

	auto* Item = NewObject<UFOLDItemDefinition>();
	auto* Quest = NewObject<UFOLDStoryDefinition>();
	auto& Second = Node.Replies.AddDefaulted_GetRef();
	Second.ID = FGuid::NewGuid();
	Second.Next = End;
	Second.Text = FText::FromString(TEXT("Finish"));
	auto& Required = Second.Visible.Groups.AddDefaulted_GetRef().Checks.AddDefaulted_GetRef();
	Required.Source = EFOLDValue::Item;
	Required.Item = Item;
	auto& Completed = Second.Available.Groups.AddDefaulted_GetRef().Checks.AddDefaulted_GetRef();
	Completed.Source = EFOLDValue::QuestCompleted;
	Completed.Quest = Quest;
	Completed.Comparison = EFOLDCompare::Equal;
	Completed.Threshold = 0;

	FFOLDDialogueSession Session;
	FFOLDRulePlan Plan;
	Plan.State.Hero.Skills.Add(FOLDTags::Use, 49);
	if (!TestTrue(TEXT("Start"), Session.Start(*Asset, Plan))) return false;
	auto View = Session.Describe(*Asset, Plan.State, true);
	TestTrue(TEXT("Low skill and missing item"), View.Responses.Num() == 1 && !View.HasEnabledResponse());
	TestTrue(TEXT("Profile warning identifies node"), !View.Notice.IsEmpty() && !View.Diagnostics.IsEmpty()
		&& View.Diagnostics[0].Contains(Speech.ToString().Left(8)));
	Plan.State.Hero.Skills.Add(FOLDTags::Use, 50);
	Plan.State.Hero.Items.Add(Item, 1);
	Plan.State.Quests.Add(Quest, NAME_None);
	View = Session.Describe(*Asset, Plan.State);
	if (!TestTrue(TEXT("Only skill answer enabled"), View.Responses.Num() == 2
		&& View.Responses[0].bEnabled && !View.Responses[1].bEnabled)) return false;
	const auto Token = View.Responses[0].Token;
	if (!TestTrue(TEXT("Apply once"), Session.Choose(*Asset, Token, Plan))) return false;
	TestFalse(TEXT("Stale click"), Session.Choose(*Asset, Token, Plan));
	TestFalse(TEXT("Forged repeat"), Session.Choose(*Asset, {Session.ID, Session.Step, Ask}, Plan));
	TestTrue(TEXT("No repeat reward"), Plan.State.Experience == 1 && Plan.State.ChosenReplies.Contains(Ask));
	View = Session.Describe(*Asset, Plan.State);
	TestTrue(TEXT("Chosen hidden, quest completed"), View.Responses.Num() == 1 && !View.HasEnabledResponse());
	Node.Replies[0].Repeat = EFOLDReplyRepeat::Disable;
	View = Session.Describe(*Asset, Plan.State);
	TestTrue(TEXT("Disabled with explanation"), View.Responses.Num() == 2 && !View.Responses[0].bEnabled
		&& !View.Responses[0].Reason.IsEmpty());
	Node.Replies[0].Repeat = EFOLDReplyRepeat::Allow;
	View = Session.Describe(*Asset, Plan.State);
	TestTrue(TEXT("Repeatable with history"), View.Responses.Num() == 2 && View.Responses[0].bEnabled
		&& View.Responses[0].bPreviouslyChosen);

	// A later automatic step must not publish the earlier debit or reputation change.
	const auto Effect = FGuid::NewGuid();
	Node.Replies[0].Next = Effect;
	FFOLDRuleChange Debit;
	Debit.Kind = EFOLDChange::TakeItem;
	Debit.Item = Item;
	Node.Replies[0].Effects.Actions.Add(Debit);
	auto& Rep = Node.Replies[0].Effects.Actions.AddDefaulted_GetRef();
	Rep.Kind = EFOLDChange::Reputation;
	Rep.Tag = FOLDTags::Inspect;
	auto& Late = Asset->Nodes.Add(Effect);
	Late.Kind = EFOLDDialogueKind::Effect;
	Late.Effects.Actions.Add(Debit);
	Late.Next = End;
	TestFalse(TEXT("Refuse second debit"), Session.Choose(*Asset, {Session.ID, Session.Step, Ask}, Plan));
	TestTrue(TEXT("Entire choice rolled back"), Plan.State.Experience == 1 && Session.Step == 1
		&& Plan.State.Hero.Items.FindRef(Item) == 1 && !Plan.State.Reputation.Contains(FOLDTags::Inspect));
	return true;
}
#endif
