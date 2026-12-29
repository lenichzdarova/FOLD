#include "FOLDDialogueGraph.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "EdGraph/EdGraphPin.h"
#include "Combat/FOLDEncounterRoster.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDDialogueGraphTest, "FOLD.Dialogue.Graph",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDDialogueGraphTest::RunTest(const FString& Parameters)
{
	auto* Asset = NewObject<UFOLDDialogueDefinition>();
	auto* Graph = UFOLDDialogueGraph::Open(*Asset);
	if (!TestTrue(TEXT("Template"), Graph->Nodes.Num() == 2)) return false;
	auto* Speech = CastChecked<UFOLDDialogueGraphNode>(Graph->Nodes[0]);
	auto& Replies = Speech->Data.Replies;
	const auto Original = Replies[0].ID;
	const auto End = Graph->Nodes[1]->NodeGuid;
	auto* Exit = CastChecked<UFOLDDialogueGraphNode>(Graph->Nodes[1]);
	Exit->Data.Exit = EFOLDDialogueExit::Combat;
	Exit->Data.Roster = NewObject<UFOLDEncounterRoster>();
	Graph->Compile();
	TestTrue(TEXT("Combat exit keeps roster strategy"), Asset->Nodes.FindChecked(End).Roster == Exit->Data.Roster);
	Exit->Data.Exit = EFOLDDialogueExit::Leave;
	Graph->Compile();
	TestNull(TEXT("Leave drops stale combat references"), Asset->Nodes.FindChecked(End).Roster.Get());
	const auto Copy = Replies[0];
	Replies.Add(Copy);
	Speech->AllocateDefaultPins();
	TestTrue(TEXT("Duplicate regenerates ID"), Replies[1].ID.IsValid() && Replies[1].ID != Original);
	Replies.Swap(0, 1);
	Speech->AllocateDefaultPins();
	Graph->Compile();
	const auto& Compiled = Asset->Nodes.FindChecked(Asset->Entry).Replies;
	TestTrue(TEXT("Original connection follows ID"), Compiled[1].ID == Original && Compiled[1].Next == End);
	TestFalse(TEXT("Copy has no implicit link"), Compiled[0].Next.IsValid());
	Replies.RemoveAt(1);
	Speech->AllocateDefaultPins();
	Graph->Compile();
	TestTrue(TEXT("Deleted answer unlinks destination"), Graph->Nodes[1]->Pins[0]->LinkedTo.IsEmpty());
	// Look beyond the shortened title without changing links, assets or selection.
	const int32 OriginalCount = Graph->Nodes.Num();
	FFOLDDialogueNode Line;
	Line.Kind = EFOLDDialogueKind::Speech;
	Line.Text = FText::FromString(TEXT("Доставить лекарство"));
	for (int32 Index = 0; Index < 150; ++Index)
		Graph->Insert(Line, FVector2f(Index * 450.f, 0.f), false);
	auto* Last = CastChecked<UFOLDDialogueGraphNode>(Graph->Nodes.Last());
	Last->Data.Text = FText::FromString(TEXT("Где искать футляр с синей полосой для ампулы?"));
	Replies[0].Text = FText::FromString(TEXT("Как хранить ампулу?"));
	TestTrue(TEXT("Reply and wrap"), Graph->FindNextLine(TEXT(" ампул "), Last) == Speech);
	TestTrue(TEXT("Full text"), Graph->FindNextLine(TEXT("ампул"), Speech) == Last);
	TestTrue(TEXT("Reply ID"), Graph->FindNextLine(Replies[0].ID.ToString(), nullptr) == Speech);
	TestTrue(TEXT("Short node ID"), Graph->FindNextLine(Last->NodeGuid.ToString().Left(8), nullptr) == Last);
	TestNull(TEXT("Missing result"), Graph->FindNextLine(TEXT("отсутствует"), Speech));
	TestNull(TEXT("Blank input"), Graph->FindNextLine(TEXT("  "), Last));
	TestEqual(TEXT("No new links or nodes from search"), Graph->Nodes.Num(), OriginalCount + 150);
	return true;
}
#endif
