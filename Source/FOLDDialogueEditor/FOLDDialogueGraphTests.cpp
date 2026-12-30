#include "FOLDDialogueGraph.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "EdGraph/EdGraphPin.h"
#include "Combat/FOLDEncounterRoster.h"
#include "Misc/AutomationTest.h"
#include "Editor.h"
#include "Editor/TransBuffer.h"
#include "UObject/StrongObjectPtrTemplates.h"
#include "GraphEditor.h"
#include "FOLDDialoguePreview.h"
#include "HAL/PlatformTime.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDStoredGraphTest, "FOLD.Dialogue.StoredGraph",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDStoredGraphTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Path : {TEXT("/Game/Dialogues/DLG_Serum.DLG_Serum"), TEXT("/Game/Dialogues/DLG_Warden.DLG_Warden")})
	{
		auto* Asset = LoadObject<UFOLDDialogueDefinition>(nullptr, Path);
		const auto* Graph = Asset ? Cast<UFOLDDialogueGraph>(Asset->EditorGraph) : nullptr;
		if (!TestTrue(Path, Graph && Graph->IsEntry(Asset->Entry) && Graph->Nodes.Num() == Asset->Nodes.Num()))
			return false;

		// Read pins without recompiling the production asset in the designer's session.
		TSet<FGuid> Seen;
		for (const auto& Item : Graph->Nodes)
		{
			const auto* Node = Cast<UFOLDDialogueGraphNode>(Item);
			const auto* Line = Node ? Asset->Nodes.Find(Node->NodeGuid) : nullptr;
			if (!TestTrue(TEXT("Unique saved node"), Line && !Seen.Contains(Node->NodeGuid))) return false;
			Seen.Add(Node->NodeGuid);
			const auto Exported = Node->ExportNode();
			if (!TestTrue(FString::Printf(TEXT("Graph matches runtime %s %s"), Path, *Node->NodeGuid.ToString()),
				FFOLDDialogueNode::StaticStruct()->CompareScriptStruct(Line, &Exported, 0))) return false;
		}
		if (Asset->GetFName() == TEXT("DLG_Serum"))
		{
			const FGuid Warehouse(0xf01d0012, 0xd0c70001, 0x927c441a, 0xb9ed02a3);
			const auto* Topic = Graph->FindNextLine(Warehouse.ToString(), nullptr);
			if (!TestTrue(TEXT("Shared warehouse has both callers"), Topic && Graph->FindCallers(Topic->NodeGuid).Num() == 2))
				return false;
			for (const auto ID : Graph->FindCallers(Topic->NodeGuid))
			{
				const auto* Caller = Graph->FindNextLine(ID.ToString(), nullptr);
				TestTrue(TEXT("Jump back to caller by ID"), Caller && Caller->NodeGuid == ID);
			}
		}
	}
	return true;
}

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
	const auto Issues = Asset->CollectIssues();
	TestTrue(TEXT("Dangling reply is identified by its own pin after reordering"),
		Issues.ContainsByPredicate([&](const FFOLDDialogueIssue& Issue)
		{
			return Issue.Node == Asset->Entry && Issue.Reply == Compiled[0].ID && !Issue.bWarning
				&& Issue.Message.Contains(TEXT("Ответ 1")) && Issue.Message.Contains(TEXT("Выход не подключён"));
		}));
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDDialogueScaleTest, "FOLD.Dialogue.AuthoringScale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDDialogueScaleTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Idle editor transaction buffer"), GEditor && GEditor->Trans
		&& !GUndo && !GIsTransacting && !GEditor->Trans->IsActive())) return false;
	for (const int32 Count : {50, 100, 300})
	{
		auto* Asset = NewObject<UFOLDDialogueDefinition>(GetTransientPackage(), NAME_None, RF_Transactional);
		TArray<FGuid> IDs;
		for (int32 Index = 0; Index < Count; ++Index) IDs.Add(FGuid::NewGuid());
		Asset->Entry = IDs[0];
		Asset->Nodes.Add(IDs.Last()).Kind = EFOLDDialogueKind::End;
		for (int32 Index = 0; Index < Count - 1; ++Index)
		{
			auto& Node = Asset->Nodes.Add(IDs[Index]);
			Node.Text = FText::FromString(FString::Printf(TEXT("Смена %03d"), Index));
			auto& Next = Node.Replies.AddDefaulted_GetRef();
			Next.ID = FGuid::NewGuid();
			Next.Next = IDs[Index + 1];
			Next.Text = FText::FromString(TEXT("Дальше"));
			auto& Leave = Node.Replies.AddDefaulted_GetRef();
			Leave.ID = FGuid::NewGuid();
			Leave.Next = IDs.Last();
			Leave.Text = FText::FromString(TEXT("Уйти"));
		}

		// Isolate undo/redo from the designer's transaction history.
		auto* History = NewObject<UTransBuffer>();
		History->Initialize(32 * 1024 * 1024);
		// EdGraphPin consults GEditor->Trans when resolving reciprocal links during undo.
		// Keep the real history alive and restore it even on a failed assertion.
		const TStrongObjectPtr<UTransactor> OriginalHistory(GEditor->Trans.Get());
		TGuardValue<TObjectPtr<UTransactor>> ActiveHistory(GEditor->Trans, TObjectPtr<UTransactor>(History));
		const double Start = FPlatformTime::Seconds();
		auto* Graph = UFOLDDialogueGraph::Open(*Asset);
		TSharedPtr<SGraphEditor> Canvas = SNew(SGraphEditor).GraphToEdit(Graph);
		TSharedPtr<SFOLDDialoguePreview> Preview = SNew(SFOLDDialoguePreview, Asset);
		Graph->OnCompiled.AddSP(Preview.ToSharedRef(), &SFOLDDialoguePreview::Recompile);
		const double Open = FPlatformTime::Seconds();
		if (!TestEqual(TEXT("All nodes imported"), Graph->Nodes.Num(), Count)) return false;
		const auto* Match = Graph->FindNextLine(FString::Printf(TEXT("Смена %03d"), Count - 2), nullptr);
		if (!TestTrue(TEXT("Last line found"), Match && Match->NodeGuid == IDs[Count - 2])) return false;
		const double Found = FPlatformTime::Seconds();
		const auto Check = [&](int32 NextIndex)
		{
			for (int32 Index = 0; Index < Count - 1; ++Index)
			{
				const auto* Node = Asset->Nodes.Find(IDs[Index]);
				if (!Node || Node->Replies.Num() != 2 || Node->Replies[NextIndex].Next != IDs[Index + 1]
					|| Node->Replies[1 - NextIndex].Next != IDs.Last()) return false;
			}
			return Preview->GetIssues().IsEmpty() && Preview->CurrentNode() == Asset->Entry;
		};
		History->Begin(TEXT("FOLD"), NSLOCTEXT("FOLD", "ScaleSwap", "Поменять ответы местами"));
		for (const auto& Item : Graph->Nodes)
		{
			auto* Line = CastChecked<UFOLDDialogueGraphNode>(Item);
			if (Line->Data.Kind != EFOLDDialogueKind::Speech) continue;
			Line->Modify();
			Line->Data.Replies.Swap(0, 1);
			Line->AllocateDefaultPins();
		}
		Graph->Compile();
		Graph->NotifyGraphChanged();
		History->End();
		const double Edited = FPlatformTime::Seconds();
		TestTrue(TEXT("Batch changed every line"), Check(1));
		if (!TestTrue(TEXT("Undo"), History->Undo())) return false;
		Graph->Compile();
		TestTrue(TEXT("Undo restored connections"), Check(0));
		const double Undone = FPlatformTime::Seconds();
		if (!TestTrue(TEXT("Redo"), History->Redo())) return false;
		Graph->Compile();
		TestTrue(TEXT("Redo restored reordered connections"), Check(1));
		const double Redone = FPlatformTime::Seconds();
		TWeakPtr<SFOLDDialoguePreview> WeakPreview = Preview;
		TWeakPtr<SGraphEditor> WeakCanvas = Canvas;
		Preview.Reset();
		Canvas.Reset();
		TestTrue(TEXT("Closing releases both widgets"), !WeakPreview.IsValid() && !WeakCanvas.IsValid());
		AddInfo(FString::Printf(TEXT("Authoring %d nodes (ms) open=%.2f search=%.2f edit=%.2f undo=%.2f redo=%.2f release=%.2f"),
			Count, (Open - Start) * 1000, (Found - Open) * 1000, (Edited - Found) * 1000,
			(Undone - Edited) * 1000, (Redone - Undone) * 1000, (FPlatformTime::Seconds() - Redone) * 1000));
	}
	return true;
}
#endif
