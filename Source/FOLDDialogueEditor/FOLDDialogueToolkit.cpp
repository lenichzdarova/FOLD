#include "FOLDDialogueToolkit.h"

#include "Editor.h"
#include "EdGraph/EdGraphPin.h"
#include "Input/PopupMethodReply.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Text/STextBlock.h"
#include "FOLDDialogueGraph.h"
#include "FOLDDialoguePreview.h"
#include "Framework/Commands/GenericCommands.h"
#include "Framework/Commands/UICommandList.h"
#include "IDetailsView.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"

namespace
{
	const FName DialogueTab(TEXT("FOLDDialogueCanvas"));
}

void FFOLDDialogueToolkit::Open(UFOLDDialogueDefinition& Definition, EToolkitMode::Type Mode,
	const TSharedPtr<IToolkitHost>& Host)
{
	Asset = &Definition;
	Graph = UFOLDDialogueGraph::Open(Definition);
	Graph->OnCompiled.AddSP(this, &FFOLDDialogueToolkit::Refresh);
	GEditor->RegisterForUndo(this);

	const auto Layout = FTabManager::NewLayout("FOLDDialogue_v1")
		->AddArea(FTabManager::NewPrimaryArea()->SetOrientation(Orient_Vertical)
			->Split(FTabManager::NewStack()->AddTab(DialogueTab, ETabState::OpenedTab)->SetHideTabWell(true)));
	InitAssetEditor(Mode, Host, GetToolkitFName(), Layout, true, true, &Definition);
}

FFOLDDialogueToolkit::~FFOLDDialogueToolkit()
{
	if (Graph.IsValid()) Graph->OnCompiled.RemoveAll(this);
	if (GEditor) GEditor->UnregisterForUndo(this);
}

void FFOLDDialogueToolkit::RegisterTabSpawners(const TSharedRef<FTabManager>& Manager)
{
	FAssetEditorToolkit::RegisterTabSpawners(Manager);
	Manager->RegisterTabSpawner(DialogueTab, FOnSpawnTab::CreateSP(this, &FFOLDDialogueToolkit::Spawn))
		.SetDisplayName(GetBaseToolkitName());
}

void FFOLDDialogueToolkit::UnregisterTabSpawners(const TSharedRef<FTabManager>& Manager)
{
	Manager->UnregisterTabSpawner(DialogueTab);
	FAssetEditorToolkit::UnregisterTabSpawners(Manager);
}

TSharedRef<SDockTab> FFOLDDialogueToolkit::Spawn(const FSpawnTabArgs& Args)
{
	auto& Properties = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	FDetailsViewArgs Options;
	Options.bHideSelectionTip = true;
	Options.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	Details = Properties.CreateDetailView(Options);
	Details->SetObject(Asset.Get());
	Details->OnFinishedChangingProperties().AddSPLambda(this, [this](const FPropertyChangedEvent&) { Refresh(); });

	auto Commands = MakeShared<FUICommandList>();
	Commands->MapAction(FGenericCommands::Get().Delete, FExecuteAction::CreateSP(this, &FFOLDDialogueToolkit::RemoveSelection));
	SGraphEditor::FGraphEditorEvents Events;
	Events.OnSelectionChanged = SGraphEditor::FOnSelectionChanged::CreateSP(this, &FFOLDDialogueToolkit::Select);
	SAssignNew(Canvas, SGraphEditor).GraphToEdit(Graph.Get()).GraphEvents(Events).AdditionalCommands(Commands);
	SAssignNew(Preview, SFOLDDialoguePreview, Asset.Get());

	return SNew(SDockTab).TabRole(ETabRole::PanelTab)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(4)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[SNew(SButton).Text(FText::FromString(TEXT("Назначить вход"))).OnClicked(this, &FFOLDDialogueToolkit::MakeEntry)]
			+ SHorizontalBox::Slot().AutoWidth()
			[SNew(SButton).Text(FText::FromString(TEXT("С выбранного узла"))).OnClicked(this, &FFOLDDialogueToolkit::PreviewSelection)]
			+ SHorizontalBox::Slot().AutoWidth()
			[SNew(SButton).Text(FText::FromString(TEXT("К реплике"))).OnClicked(this, &FFOLDDialogueToolkit::Locate, false)]
			+ SHorizontalBox::Slot().AutoWidth()
			[SNew(SButton).Text(FText::FromString(TEXT("К возврату"))).OnClicked(this, &FFOLDDialogueToolkit::Locate, true)
				.IsEnabled_Lambda([Weak=TWeakPtr<SFOLDDialoguePreview>(Preview)]
				{
					const auto Panel = Weak.Pin();
					return Panel && Panel->Continuation().IsValid();
				})]
			+ SHorizontalBox::Slot().AutoWidth()
			[SNew(SButton).Text(FText::FromString(TEXT("Весь граф"))).OnClicked_Lambda([Weak = TWeakPtr<SGraphEditor>(Canvas)]()
			{
				if (auto Editor = Weak.Pin()) Editor->ZoomToFit(false);
				return FReply::Handled();
			})]
			+ SHorizontalBox::Slot().AutoWidth()
			[SNew(SButton).Text(FText::FromString(TEXT("Удалить"))).OnClicked(this, &FFOLDDialogueToolkit::DeleteSelected)]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(8, 0)
			[SAssignNew(Search, SSearchBox)
				.HintText(NSLOCTEXT("FOLD", "FindLine", "Реплика, ответ или ID · Enter — далее"))
				.OnTextCommitted(this, &FFOLDDialogueToolkit::FindLine)]
			+ SHorizontalBox::Slot().AutoWidth()
			[SNew(SComboButton).Method(EPopupMethod::UseCurrentWindow).MenuPlacement(MenuPlacement_ComboBoxRight)
				.OnGetMenuContent(this, &FFOLDDialogueToolkit::CallersMenu)
				.ToolTipText(NSLOCTEXT("FOLD", "CallersHint", "Места вызова выбранной темы или текущей реплики предпросмотра"))
				.ButtonContent()[SNew(STextBlock).Text(NSLOCTEXT("FOLD", "Callers", "Вызовы"))]]
			+ SHorizontalBox::Slot().AutoWidth()
			[SNew(SComboButton).Method(EPopupMethod::UseCurrentWindow).MenuPlacement(MenuPlacement_ComboBoxRight)
				.OnGetMenuContent(this, &FFOLDDialogueToolkit::IssuesMenu)
				.ButtonContent()[SNew(STextBlock).Text(this, &FFOLDDialogueToolkit::IssuesLabel)]]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4,0,4,4)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(.3f)
			[SAssignNew(QuestionBox,SEditableTextBox).HintText(NSLOCTEXT("FOLD","Question","Вопрос игрока к выбранной реплике"))]
			+ SHorizontalBox::Slot().FillWidth(.7f)
			[SAssignNew(AnswerBox,SEditableTextBox).HintText(NSLOCTEXT("FOLD","Answer","Ответ собеседника"))]
			+ SHorizontalBox::Slot().AutoWidth()
			[SNew(SButton).Text(NSLOCTEXT("FOLD","AddTopic","Добавить вопрос с возвратом"))
				.IsEnabled(this, &FFOLDDialogueToolkit::CanAddQuestion)
				.OnClicked(this, &FFOLDDialogueToolkit::AddQuestion)]
			+ SHorizontalBox::Slot().AutoWidth()
			[SNew(SButton).Text(NSLOCTEXT("FOLD","Promote","Последний ответ наверх"))
				.IsEnabled(this, &FFOLDDialogueToolkit::CanMoveReply)
				.OnClicked(this, &FFOLDDialogueToolkit::MoveReplyUp)]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SSplitter)
			+ SSplitter::Slot().Value(0.44f)[Canvas.ToSharedRef()]
			+ SSplitter::Slot().Value(0.26f)[Details.ToSharedRef()]
			+ SSplitter::Slot().Value(0.30f)[Preview.ToSharedRef()]
		]
	];
}

void FFOLDDialogueToolkit::Select(const FGraphPanelSelectionSet& Selection)
{
	// Editing multiple arrays together would copy reply identities between nodes.
	if (Selection.Num() == 1)
	{
		for (auto* Item : Selection)
		{
			Details->SetObject(Item);
			return;
		}
	}
	Details->SetObject(Asset.Get());
}

FReply FFOLDDialogueToolkit::MakeEntry()
{
	if (const auto* Node = Canvas->GetSingleSelectedNode())
	{
		const FScopedTransaction Transaction(NSLOCTEXT("FOLD", "SetEntry", "Изменить точку входа"));
		Graph->SetEntry(Node->NodeGuid);
	}
	return FReply::Handled();
}

FReply FFOLDDialogueToolkit::PreviewSelection()
{
	if (const auto* Node = Canvas->GetSingleSelectedNode()) Preview->Restart(Node->NodeGuid);
	return FReply::Handled();
}

FReply FFOLDDialogueToolkit::Locate(bool bReturn)
{
	Jump(bReturn ? Preview->Continuation() : Preview->CurrentNode(), {});
	return FReply::Handled();
}

void FFOLDDialogueToolkit::Jump(FGuid ID, FGuid Reply)
{
	if (!Graph.IsValid() || !ID.IsValid()) return;
	for (const auto& Node : Graph->Nodes)
	{
		if (!Node || Node->NodeGuid != ID) continue;
		Canvas->ClearSelectionSet();
		Canvas->SetNodeSelection(Node, true);
		// A menu can outlive a recompile. Resolve the pin from its stable ID at click time.
		const auto* Pin = Reply.IsValid() ? Node->FindPin(FName(*Reply.ToString()), EGPD_Output) : nullptr;
		if (Pin) Canvas->JumpToPin(Pin);
		else Canvas->JumpToNode(Node);
		return;
	}
}

TSharedRef<SWidget> FFOLDDialogueToolkit::CallersMenu()
{
	const auto* Selected = Canvas->GetSingleSelectedNode();
	const FGuid Topic = Selected ? Selected->NodeGuid : Preview->CurrentNode();
	FMenuBuilder Menu(true, nullptr);
	const auto Calls = Graph.IsValid() ? Graph->FindCallers(Topic) : TArray<FGuid>();
	if (Calls.IsEmpty())
		Menu.AddWidget(SNew(STextBlock).Text(NSLOCTEXT("FOLD", "NoCalls", "У этой темы нет вызовов")), FText::GetEmpty());
	for (const auto ID : Calls)
	{
		const auto& Caller = Asset->Nodes.FindChecked(ID);
		const auto Resume = Caller.Alternate;
		const auto* Target = Asset->Nodes.Find(Resume);
		const FText CallText = FText::Format(NSLOCTEXT("FOLD", "JumpToCall", "Вызов {0}"),
			FText::FromString(ID.ToString().Left(8)));
		Menu.AddMenuEntry(CallText, FText::FromString(ID.ToString()), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSP(this, &FFOLDDialogueToolkit::Jump, ID, FGuid())));
		if (Target)
		{
			const FString Line = Target->Text.ToString().Left(60).Replace(TEXT("\n"), TEXT(" "));
			const FText Label = FText::FromString(TEXT("↩ ") + Resume.ToString().Left(8) + TEXT("   ") + Line);
			Menu.AddMenuEntry(Label, FText::FromString(Resume.ToString()), FSlateIcon(),
				FUIAction(FExecuteAction::CreateSP(this, &FFOLDDialogueToolkit::Jump, Resume, FGuid())));
		}
	}
	return Menu.MakeWidget();
}

FText FFOLDDialogueToolkit::IssuesLabel() const
{
	return FText::Format(NSLOCTEXT("FOLD", "GraphIssues", "Диагностика ({0})"), Preview->GetIssues().Num());
}

TSharedRef<SWidget> FFOLDDialogueToolkit::IssuesMenu()
{
	FMenuBuilder Menu(true, nullptr);
	if (Preview->GetIssues().IsEmpty())
		Menu.AddWidget(SNew(STextBlock).Text(NSLOCTEXT("FOLD", "GraphOK", "Ошибок и предупреждений нет")), FText::GetEmpty());
	for (const auto& Issue : Preview->GetIssues())
	{
		const auto Label = FText::FromString((Issue.bWarning ? TEXT("⚠  ") : TEXT("Ошибка · ")) + Issue.Message);
		Menu.AddMenuEntry(Label, FText::FromString(Issue.Node.ToString()), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSP(this, &FFOLDDialogueToolkit::Jump, Issue.Node, Issue.Reply),
				FCanExecuteAction::CreateLambda([ID = Issue.Node] { return ID.IsValid(); })));
	}
	return Menu.MakeWidget();
}

void FFOLDDialogueToolkit::FindLine(const FText& Query, ETextCommit::Type Commit)
{
	if (Commit == ETextCommit::OnCleared) Search->SetError(FText::GetEmpty());
	if (Commit != ETextCommit::OnEnter || !Graph.IsValid()) return;
	auto* Found = Graph->FindNextLine(Query.ToString(), Canvas->GetSingleSelectedNode());
	Search->SetError(Found || Query.IsEmptyOrWhitespace() ? FText::GetEmpty()
		: NSLOCTEXT("FOLD", "LineNotFound", "Совпадений нет"));
	if (Found) Jump(Found->NodeGuid, {});
}

bool FFOLDDialogueToolkit::CanAddQuestion() const
{
	const auto* Parent = Cast<UFOLDDialogueGraphNode>(Canvas->GetSingleSelectedNode());
	return Parent && Parent->Data.Kind == EFOLDDialogueKind::Speech
		&& !QuestionBox->GetText().IsEmptyOrWhitespace() && !AnswerBox->GetText().IsEmptyOrWhitespace();
}

bool FFOLDDialogueToolkit::CanMoveReply() const
{
	const auto* Parent = Cast<UFOLDDialogueGraphNode>(Canvas->GetSingleSelectedNode());
	return Parent && Parent->Data.Kind == EFOLDDialogueKind::Speech && Parent->Data.Replies.Num() > 1;
}

FReply FFOLDDialogueToolkit::AddQuestion()
{
	auto* Parent = Cast<UFOLDDialogueGraphNode>(Canvas->GetSingleSelectedNode());
	if (!Parent || !Graph.IsValid()) return FReply::Handled();
	const FScopedTransaction Transaction(NSLOCTEXT("FOLD","AddQuestion","Добавить вопрос"));
	if (Graph->AddQuestion(*Parent,QuestionBox->GetText(),AnswerBox->GetText()))
	{
		QuestionBox->SetText(FText::GetEmpty());
		AnswerBox->SetText(FText::GetEmpty());
		Details->ForceRefresh();
	}
	return FReply::Handled();
}

FReply FFOLDDialogueToolkit::MoveReplyUp()
{
	auto* Parent = Cast<UFOLDDialogueGraphNode>(Canvas->GetSingleSelectedNode());
	if (!Parent || !Graph.IsValid() || Parent->Data.Replies.Num()<2) return FReply::Handled();
	const FScopedTransaction Transaction(NSLOCTEXT("FOLD","PromoteReply","Переместить ответ"));
	Parent->Modify();
	auto& Replies = Parent->Data.Replies;
	auto Reply = Replies.Pop();
	Replies.Insert(MoveTemp(Reply),0);
	Parent->AllocateDefaultPins();
	Graph->Compile();
	Graph->NotifyGraphChanged();
	Details->ForceRefresh();
	return FReply::Handled();
}

FReply FFOLDDialogueToolkit::DeleteSelected()
{
	RemoveSelection();
	return FReply::Handled();
}

void FFOLDDialogueToolkit::RemoveSelection()
{
	const auto Selection = Canvas->GetSelectedNodes();
	if (Selection.IsEmpty()) return;
	const FScopedTransaction Transaction(NSLOCTEXT("FOLD", "RemoveNodes", "Удалить узлы"));
	Canvas->ClearSelectionSet();
	Graph->Modify();
	for (auto* Item : Selection)
	{
		if (auto* Node = Cast<UFOLDDialogueGraphNode>(Item))
		{
			Node->Modify();
			Graph->RemoveNode(Node, true, true);
		}
	}
	Graph->Compile();
	Graph->NotifyGraphChanged();
}

void FFOLDDialogueToolkit::Refresh()
{
	if (Preview) Preview->Recompile();
}

void FFOLDDialogueToolkit::PostUndo(bool bSuccess)
{
	if (!bSuccess || !Canvas || !Graph.IsValid()) return;
	Canvas->ClearSelectionSet();
	Graph->NotifyGraphChanged();
	Refresh();
}
