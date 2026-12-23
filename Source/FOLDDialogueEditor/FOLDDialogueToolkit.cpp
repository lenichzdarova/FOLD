#include "FOLDDialogueToolkit.h"

#include "Editor.h"
#include "FOLDDialogueGraph.h"
#include "FOLDDialoguePreview.h"
#include "Framework/Commands/GenericCommands.h"
#include "Framework/Commands/UICommandList.h"
#include "IDetailsView.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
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
			[SNew(SButton).Text(FText::FromString(TEXT("Весь граф"))).OnClicked_Lambda([Weak = TWeakPtr<SGraphEditor>(Canvas)]()
			{
				if (auto Editor = Weak.Pin()) Editor->ZoomToFit(false);
				return FReply::Handled();
			})]
			+ SHorizontalBox::Slot().AutoWidth()
			[SNew(SButton).Text(FText::FromString(TEXT("Удалить"))).OnClicked(this, &FFOLDDialogueToolkit::DeleteSelected)]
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
	if (Preview) Preview->Restart();
}

void FFOLDDialogueToolkit::PostUndo(bool bSuccess)
{
	if (!bSuccess || !Canvas || !Graph.IsValid()) return;
	Canvas->ClearSelectionSet();
	Graph->NotifyGraphChanged();
	Refresh();
}
