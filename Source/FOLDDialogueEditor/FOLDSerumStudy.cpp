#include "FOLDDialogueGraph.h"
#include "FOLDSerumHistory.h"

#include "Dialogue/FOLDDialogueSession.h"
#include "FOLDDialogueToolkit.h"
#include "FOLDDialoguePreview.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "HAL/IConsoleManager.h"
#include "Story/FOLDStoryDefinition.h"
#include "Misc/AutomationTest.h"

namespace FOLDSerumStudy
{
	// The production definition owns all conditions, delivery effects and rewards.
	// Keep its GUIDs and copy only runtime data. Never modify the saved graph.
	bool Build(UFOLDDialogueDefinition& D, const UFOLDDialogueDefinition& Source)
	{
		// Isolate the exercise from the shipping entry branches. Follow stable reply
		// identities so moving a topic never copies the rest of the production graph.
		auto Find = [&](FGuid ID) -> const FFOLDReply*
		{
			for (const auto& Pair : Source.Nodes)
				if (const auto* Answer = Pair.Value.Replies.FindByPredicate([ID](const auto& R) { return R.ID == ID; }))
					return Answer;
			return nullptr;
		};
		const auto* StartReply = Find(FOLDNightShift::AcceptID);
		const auto* Deliver = Find(FOLDNightShift::DeliveryID);
		const auto* Thanks = Find(FOLDNightShift::NewsID);
		const auto* Exit = Find(FOLDNightShift::GoodbyeID);
		if (!StartReply || !Deliver || !Thanks || !Exit) return false;
		const FFOLDReply Accept = *StartReply;
		const auto Leave = Accept.Next;
		const auto* End = Source.Nodes.Find(Leave);
		const auto* Recovery = Source.Nodes.Find(Thanks->Next);
		if (!End || End->Kind != EFOLDDialogueKind::End || !Recovery) return false;
		D.Entry = Source.Entry;
		D.Portrait = Source.Portrait;
		D.Nodes.Add(Leave, *End);
		D.Nodes.Add(Thanks->Next, *Recovery);
		auto& Original = D.Nodes.Add(D.Entry);
		Original.Speaker = Recovery->Speaker;
		Original.Replies = {*Deliver, *Thanks, *Exit};
		Original.Replies[0].Next = Leave;
		Original.Text = FText::FromString(TEXT("Тише, они только уснули. Вы к кому?"));
		const auto Speaker = Original.Speaker;
		auto Node = [&](EFOLDDialogueKind Kind)
		{
			const auto ID = FGuid::NewGuid();
			D.Nodes.Add(ID).Kind = Kind;
			return ID;
		};
		auto Say = [&](const TCHAR* Line)
		{
			const auto ID = Node(EFOLDDialogueKind::Speech);
			auto& N = D.Nodes.FindChecked(ID);
			N.Speaker = Speaker;
			N.Text = FText::FromString(Line);
			return ID;
		};
		auto Reply = [&](FGuid From, const TCHAR* Line, FGuid To)
		{
			auto& R = D.Nodes.FindChecked(From).Replies.AddDefaulted_GetRef();
			R.ID = FGuid::NewGuid();
			R.Text = FText::FromString(Line);
			R.Next = To;
		};
		auto Call = [&](FGuid Topic, FGuid Resume)
		{
			const auto ID = Node(EFOLDDialogueKind::Call);
			auto& N = D.Nodes.FindChecked(ID);
			N.Next = Topic;
			N.Alternate = Resume;
			return ID;
		};

		const auto Ward = Say(TEXT("Троих привезли с ночной смены. Вчера ходили своими ногами. Сейчас один из них даже сына не узнаёт."));
		const auto Offer = Say(TEXT("Нужна одна ампула сыворотки. Я не могу оставить больных. Достанете её?"));
		const auto Questions = Say(TEXT("Что хотите узнать, пока я меняю повязку?"));
		const auto Patients = Say(TEXT("Все трое чистили цистерну. Лихорадка началась уже дома."));
		const auto Exposure = Say(TEXT("Слесарь первым полез внутрь. Он и заболел первым."));
		const auto Family = Say(TEXT("Его сын сидит за дверью. Обещал сводить отца на рыбалку. Мне бы продержать его до утра."));
		const auto Supply = Say(TEXT("У торговца есть запас. Ещё одну партию оставили за воротами."));
		const auto Depot = Say(TEXT("За воротами склад. Ищите ящик с ампулами. Одной хватит."));
		const auto Shop = Say(TEXT("Торговец закрывается в шесть вечера. Попробуйте предложить три перевязочных пакета."));
		const auto Decision = Say(TEXT("Мне нужно знать, ждать вас или посылать кого-то ещё."));
		const auto Later = Say(TEXT("Хорошо. Если решитесь, я буду здесь."));
		const auto Decline = Say(TEXT("Понимаю. Попрошу кого-нибудь из смены."));
		const auto Back = Node(EFOLDDialogueKind::Return);

		// Reacquire references after inserting nodes into the map.
		auto& Entry = D.Nodes.FindChecked(D.Entry);
		Reply(D.Entry, TEXT("А что у вас случилось?"), Ward);
		Entry.Replies.Last().Visible = Accept.Visible;
		Reply(D.Entry, TEXT("Вам нужна помощь с лекарством?"), Offer);
		Entry.Replies.Last().Visible = Accept.Visible;
		Entry.Replies.Swap(0, Entry.Replies.Num() - 2);
		Reply(Ward, TEXT("Чем я могу помочь?"), Offer);
		Reply(Ward, TEXT("Кого привезли?"), Call(Patients, Ward));
		Reply(Ward, TEXT("Не буду мешать."), Leave);
		Reply(Offer, TEXT("Сначала несколько вопросов."), Call(Questions, Offer));
		Reply(Offer, TEXT("Где искать склад?"), Call(Depot, Offer));
		Reply(Offer, TEXT("Я решил."), Decision);
		Reply(Offer, TEXT("Мне надо подумать."), Later);
		Reply(Questions, TEXT("Расскажите о больных."), Call(Patients, Questions));
		Reply(Questions, TEXT("Где взять лекарство?"), Call(Supply, Questions));
		Reply(Questions, TEXT("Вернёмся к вашей просьбе."), Back);
		Reply(Patients, TEXT("Кому сейчас хуже всего?"), Call(Exposure, Patients));
		Reply(Patients, TEXT("Понятно. Вернёмся назад."), Back);
		Reply(Exposure, TEXT("У него есть родные?"), Call(Family, Exposure));
		Reply(Exposure, TEXT("Вернёмся к остальным."), Back);
		Reply(Family, TEXT("Надеюсь, они ещё порыбачат."), Back);
		Reply(Supply, TEXT("Как найти склад?"), Call(Depot, Supply));
		Reply(Supply, TEXT("А если через торговца?"), Call(Shop, Supply));
		Reply(Supply, TEXT("Про лекарство всё ясно."), Back);
		Reply(Depot, TEXT("Запомнил."), Back);
		Reply(Shop, TEXT("Спасибо за совет."), Back);
		D.Nodes.FindChecked(Decision).Replies.Add(Accept);
		Reply(Decision, TEXT("Я ещё подумаю."), Later);
		Reply(Decision, TEXT("Нет. Ищите другого."), Decline);
		Reply(Decision, TEXT("Прежде чем решу, уточню ещё кое-что."), Call(Questions, Decision));
		Reply(Later, TEXT("До встречи."), Leave);
		Reply(Decline, TEXT("Удачи, доктор."), Leave);
		return true;
	}

	UFOLDDialogueDefinition* MakeStudy()
	{
		const auto* Source = LoadObject<UFOLDDialogueDefinition>(nullptr, TEXT("/Game/Dialogues/DLG_Serum.DLG_Serum"));
		auto* D = NewObject<UFOLDDialogueDefinition>(GetTransientPackage(), NAME_None, RF_Transactional | RF_Transient);
		return Source && Build(*D, *Source) ? D : nullptr;
	}

	static constexpr TCHAR StudyPackage[] = TEXT("/Game/Developers/FOLDStudy/DLG_NightShiftStudy");

	UFOLDDialogueDefinition* OpenCopy()
	{
		const FString Path(StudyPackage);
		const FString Name = FPackageName::GetLongPackageAssetName(Path);
		const FString ObjectPath = Path + TEXT(".") + Name;
		if (auto* Existing = FindObject<UFOLDDialogueDefinition>(nullptr,*ObjectPath)) return Existing;
		if (FPackageName::DoesPackageExist(Path)) return LoadObject<UFOLDDialogueDefinition>(nullptr,*ObjectPath);
		auto* Source = MakeStudy();
		if (!Source || FindPackage(nullptr,*Path)) return nullptr;
		auto* Package = CreatePackage(*Path);
		Package->FullyLoad();
		auto* Copy = NewObject<UFOLDDialogueDefinition>(Package,FName(*Name),RF_Public | RF_Standalone | RF_Transactional);
		Copy->Entry = Source->Entry;
		Copy->Nodes = Source->Nodes;
		Copy->Portrait = Source->Portrait;
		UFOLDDialogueGraph::Open(*Copy);
		FAssetRegistryModule::AssetCreated(Copy);
		Copy->MarkPackageDirty();
		return Copy;
	}

	static FAutoConsoleCommandWithWorld BindStudy(TEXT("FOLD.Dialogue.UseSerumStudy"),
		TEXT("Use the saved study for the doctor in the current PIE world only."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (!World || World->WorldType != EWorldType::PIE || UFOLDDialogueSubsystem::IsTalking(World)) return;
			auto* Source = LoadObject<UFOLDDialogueDefinition>(nullptr,TEXT("/Game/Dialogues/DLG_Serum.DLG_Serum"));
			auto* System = World->GetSubsystem<UFOLDDialogueSubsystem>();
			auto* Study = FPackageName::DoesPackageExist(StudyPackage) ? OpenCopy() : nullptr;
			TArray<FString> Errors, Warnings;
			if (System && Source && Study && Study->Validate(Errors,Warnings))
			{
				System->PreviewOverrides.Add(Source, Study);
				UE_LOG(LogTemp, Display, TEXT("PIE dialogue override: %s"),*Study->GetPathName());
			}
			else UE_LOG(LogTemp, Error, TEXT("Save and validate the study copy before binding to PIE."));
		}));

	static FAutoConsoleCommand Preview(TEXT("FOLD.Dialogue.OpenSerumStudy"),
		TEXT("Open a temporary study. Add Copy to create or reopen an editable developer asset."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			if (auto* Study = Args.Contains(TEXT("Copy")) ? OpenCopy() : MakeStudy())
			{
				auto Toolkit = MakeShared<FFOLDDialogueToolkit>();
				Toolkit->Open(*Study, EToolkitMode::Standalone, nullptr);
			}
			else UE_LOG(LogTemp, Error, TEXT("Cannot build study from DLG_Serum. Check the quest offer."));
		}));
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Framework/MultiBox/MultiBox.h"
#include "Layout/Children.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	// Exercise the actual Slate delegates without opening a window or taking keyboard focus.
	TSharedPtr<SButton> FindReplyButton(TSharedRef<SWidget> Widget, const FString& Label, TSharedPtr<SButton> Button = {})
	{
		if (Widget->GetType() == FName(TEXT("SButton"))) Button = StaticCastSharedRef<SButton>(Widget);
		if (Button && Widget->GetType() == FName(TEXT("STextBlock"))
			&& StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString() == Label) return Button;
		FChildren* Children = Widget->GetChildren();
		for (int32 I = 0; Children && I < Children->Num(); ++I)
		{
			if (auto Found = FindReplyButton(Children->GetChildAt(I), Label, Button)) return Found;
		}
		return {};
	}

	TArray<FUIAction> MenuActions(TSharedRef<SWidget> Menu)
	{
		TArray<FUIAction> Actions;
		if (Menu->GetType() != FName(TEXT("SMultiBoxWidget"))) return Actions;
		for (const auto& Block : StaticCastSharedRef<SMultiBoxWidget>(Menu)->GetMultiBox()->GetBlocks())
		{
			if (Block->GetType() == EMultiBlockType::MenuEntry) Actions.Add(Block->GetDirectActions());
		}
		return Actions;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDSerumStudyTest, "FOLD.Dialogue.SerumStudy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDSerumStudyTest::RunTest(const FString& Parameters)
{
	auto* D = FOLDSerumStudy::MakeStudy();
	auto* Quest = LoadObject<UFOLDStoryDefinition>(nullptr, TEXT("/Game/Data/Q_Serum.Q_Serum"));
	if (!TestNotNull(TEXT("Study"), D) || !TestNotNull(TEXT("Quest"), Quest)) return false;
	const auto Before = D->Nodes;
	auto* Graph = UFOLDDialogueGraph::Open(*D);
	Graph->Compile();
	TArray<FString> Errors, Warnings;
	if (!D->Validate(Errors, Warnings))
	{
		for (const auto& Error : Errors) AddError(Error);
		return false;
	}
	if (!TestEqual(TEXT("Node count"), D->Nodes.Num(), Before.Num())) return false;
	for (const auto& Pair : Before)
	{
		const auto* After = D->Nodes.Find(Pair.Key);
		if (!TestTrue(TEXT("Connections survive graph import"), After && Pair.Value.Destinations() == After->Destinations())) return false;
		if (!TestEqual(TEXT("Reply count"), Pair.Value.Replies.Num(), After->Replies.Num())) return false;
		for (int32 I = 0; I < After->Replies.Num(); ++I)
			if (!TestTrue(TEXT("Stable reply ID"), Pair.Value.Replies[I].ID == After->Replies[I].ID)) return false;
	}
	FFOLDRulePlan Plan;
	FFOLDDialogueSession Session;
	auto Pick = [&](int32 Index)
	{
		const auto V = Session.Describe(*D, Plan.State);
		return V.Responses.IsValidIndex(Index) && V.Responses[Index].bEnabled
			&& Session.Choose(*D, V.Responses[Index].Token, Plan);
	};
	if (!TestTrue(TEXT("Greeting to offer"), Session.Start(*D, Plan) && Pick(0) && Pick(0))) return false;
	const auto Offer = Session.Current;
	const auto Old = Session.Describe(*D, Plan.State);
	if (!TestTrue(TEXT("Deep branch"), Pick(0) && Pick(0) && Pick(0) && Pick(0)
		&& Session.Returns.Num() == 4)) return false;
	if (!TestTrue(TEXT("Unwind to questions"), Pick(0) && Pick(1) && Pick(1))) return false;
	const auto Questions = Session.Current;
	if (!TestTrue(TEXT("Ask about both routes"), Pick(1) && Pick(0) && Pick(0) && Pick(1)
		&& Pick(0) && Pick(2) && Session.Current == Questions && Pick(2)
		&& Session.Current == Offer && Session.Returns.IsEmpty())) return false;
	if (!TestTrue(TEXT("Earlier visit token"), !Old.Responses.IsEmpty())) return false;
	TestFalse(TEXT("Reject stale input"), Session.Choose(*D, Old.Responses[0].Token, Plan));
	for (int32 Cycle = 0; Cycle < 100; ++Cycle)
	{
		if (!TestTrue(TEXT("Repeat depot question"), Pick(1) && Pick(0)
			&& Session.Current == Offer && Session.Returns.IsEmpty())) return false;
	}
	if (!TestTrue(TEXT("Delay"), Pick(2) && Pick(1) && Pick(0) && Session.bFinished && !Plan.State.Quests.Contains(Quest))) return false;
	if (!TestTrue(TEXT("Decline"), Session.Start(*D, Plan) && Pick(0) && Pick(0) && Pick(2)
		&& Pick(2) && Pick(0) && Session.bFinished && !Plan.State.Quests.Contains(Quest))) return false;
	if (!TestTrue(TEXT("Reopen offer"), Session.Start(*D, Plan) && Pick(0) && Pick(0) && Pick(2))) return false;
	const auto Decision = Session.Current;
	if (!TestTrue(TEXT("Resume decision after questions"), Pick(3) && Pick(2) && Session.Current == Decision)) return false;
	if (!TestTrue(TEXT("Explicit acceptance"), Pick(0) && Session.bFinished && Plan.State.Quests.FindRef(Quest) == Quest->Entry)) return false;
	if (!Session.Start(*D, Plan)) return false;
	const auto Active = Session.Describe(*D, Plan.State);
	TestTrue(TEXT("Only exit and locked delivery without medicine"), Active.Responses.Num() == 2
		&& Active.Responses[0].bEnabled && !Active.Responses[1].bEnabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDDialogueReplayTest, "FOLD.Dialogue.Replay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDDialogueReplayTest::RunTest(const FString& Parameters)
{
	auto* D = FOLDSerumStudy::MakeStudy();
	if (!TestNotNull(TEXT("Study"),D)) return false;
	auto Preview = SNew(SFOLDDialoguePreview,D);
	for (int32 I=0; I<6; ++I)
	{
		const auto View = Preview->Session.Describe(*D,Preview->Plan.State);
		if (!TestFalse(TEXT("Deep route available"),View.Responses.IsEmpty())) return false;
		Preview->Respond(View.Responses[0].Token);
	}
	const auto Current = Preview->CurrentNode();
	const auto Stack = Preview->Session.Returns;
	if (!TestEqual(TEXT("Depth"), Stack.Num(),4)) return false;
	auto& Entry = D->Nodes.FindChecked(D->Entry);
	Entry.Replies.Swap(0,1);
	Preview->Recompile();
	TestTrue(TEXT("Reorder preserves path and continuations"),
		Preview->CurrentNode()==Current && Preview->Session.Returns==Stack);
	Entry.Replies[1].ID = FGuid::NewGuid();
	Preview->Recompile();
	TestTrue(TEXT("Stop before missing response"), Preview->CurrentNode()==D->Entry
		&& Preview->Path.IsEmpty() && Preview->Session.Returns.IsEmpty());

	const FGuid Ward = Entry.Replies[1].Next;
	const auto& WardLine = D->Nodes.FindChecked(Ward);
	const FGuid Topic = D->Nodes.FindChecked(WardLine.Replies[1].Next).Next;
	auto* Graph = UFOLDDialogueGraph::Open(*D);
	const auto Calls = Graph->FindCallers(Topic);
	if (!TestEqual(TEXT("Patients has two calls"), Calls.Num(), 2)) return false;
	const auto A = D->Nodes.FindChecked(Calls[0]).Alternate;
	const auto B = D->Nodes.FindChecked(Calls[1]).Alternate;
	TestTrue(TEXT("Distinct returns, one to ward"), A != B && (A == Ward || B == Ward));
	TestTrue(TEXT("No caller of the main entry"), Graph->FindCallers(D->Entry).IsEmpty());
	const auto Toolkit = MakeShared<FFOLDDialogueToolkit>();
	Toolkit->Asset = D;
	// Without InitAssetEditor there is no window. The toolkit destructor still notifies the subsystem.
	GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->NotifyAssetOpened(D, &Toolkit.Get());
	Toolkit->Graph = Graph;
	Toolkit->Canvas = SNew(SGraphEditor).GraphToEdit(Graph);
	Toolkit->Preview = Preview;
	Toolkit->Jump(Topic, {});
	const auto Actions = MenuActions(Toolkit->CallersMenu());
	if (!TestEqual(TEXT("One menu entry per call and return"), Actions.Num(), 4)) return false;
	const TArray<FGuid> Destinations{Calls[0], A, Calls[1], B};
	for (int32 I = 0; I < Actions.Num(); ++I)
	{
		if (!TestTrue(TEXT("Execute navigation"), Actions[I].Execute())) return false;
		const auto* Selected = Toolkit->Canvas->GetSingleSelectedNode();
		if (!TestTrue(TEXT("Correct destination"), Selected && Selected->NodeGuid == Destinations[I])) return false;
	}
	Preview->Restart(Ward);
	const auto First = Preview->Session.Describe(*D, Preview->Plan.State);
	if (!TestFalse(TEXT("Ward choices"), First.Responses.IsEmpty())) return false;
	Preview->Respond(First.Responses[0].Token);
	Preview->RepeatPreview();
	Preview->RepeatPreview();
	const auto Second = Preview->Session.Describe(*D, Preview->Plan.State);
	if (!TestFalse(TEXT("Second meeting choices"), Second.Responses.IsEmpty())) return false;
	Preview->Respond(Second.Responses[0].Token);
	const auto Expected = Preview->CurrentNode();
	const auto Route = Preview->Path;
	TestEqual(TEXT("Two choices across three meetings"), Route.Num(), 2);
	auto& Exit = D->Nodes.FindChecked(D->Entry).Replies[0];
	const auto Destination = Exit.Next;
	Exit.Next.Invalidate();
	Preview->Recompile();
	TestFalse(TEXT("Incomplete edit suspends preview"), Preview->CanRepeat());
	const auto Problems = MenuActions(Toolkit->IssuesMenu());
	if (!TestTrue(TEXT("Broken link has a working menu action"), !Problems.IsEmpty() && Problems[0].Execute())) return false;
	const auto* Broken = Toolkit->Canvas->GetSingleSelectedNode();
	TestTrue(TEXT("Diagnostic selects the broken reply's node"), Broken && Broken->NodeGuid == D->Entry);
	Exit.Next = Destination;
	Preview->Recompile();
	TestTrue(TEXT("Replay retains selected start even across consecutive meetings and a broken link"),
		Preview->CanRepeat() && Preview->StartNode == Ward && Preview->CurrentNode() == Expected
		&& Preview->Encounters == TArray<int32>{1, 1} && Preview->Path == Route);

	// Drive the actual preview through several endings, then replay after an edit.
	auto* Quest = LoadObject<UFOLDStoryDefinition>(nullptr, TEXT("/Game/Data/Q_Serum.Q_Serum"));
	if (!TestNotNull(TEXT("Quest"), Quest)) return false;
	D->Nodes.FindChecked(D->Entry).Replies.Swap(0, 1);
	Preview->Restart(Ward);
	auto Pick = [&](int32 Index)
	{
		const auto View = Preview->Session.Describe(*D, Preview->Plan.State);
		if (!View.Responses.IsValidIndex(Index) || !View.Responses[Index].bEnabled) return false;
		const FString Label = FString::Printf(TEXT("%d.  %s"), Index + 1, *View.Responses[Index].Text.ToString());
		const auto Button = FindReplyButton(Preview->Monitor.ToSharedRef(), Label);
		if (!Button || !Button->IsEnabled()) return false;
		const int32 Steps = Preview->Path.Num();
		Button->SimulateClick();
		return Preview->Path.Num() == Steps + 1;
	};
	if (!TestTrue(TEXT("Defer without a quest"), Pick(0) && Pick(3) && Pick(0)
		&& Preview->Session.bFinished && !Preview->Plan.State.Quests.Contains(Quest))) return false;
	Preview->RepeatPreview();
	if (!TestTrue(TEXT("Decline without a quest"), Pick(0) && Pick(0) && Pick(2) && Pick(2) && Pick(0)
		&& Preview->Session.bFinished && !Preview->Plan.State.Quests.Contains(Quest))) return false;
	Preview->RepeatPreview();
	if (!TestTrue(TEXT("Revisit decision and accept"), Pick(0) && Pick(0) && Pick(2) && Pick(3)
		&& Pick(2) && Pick(0) && Preview->Session.bFinished)) return false;
	Preview->RepeatPreview();
	const auto AcceptedRoute = Preview->Path;
	Preview->Recompile();
	const auto Active = Preview->Session.Describe(*D, Preview->Plan.State);
	TestTrue(TEXT("Recompiled preview retains acceptance and locked delivery"), Preview->Path == AcceptedRoute
		&& Preview->Plan.State.Quests.FindRef(Quest) == Quest->Entry && Active.Responses.Num() == 2
		&& Active.Responses[0].bEnabled && !Active.Responses[1].bEnabled);
	return true;
}
#endif
