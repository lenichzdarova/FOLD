#pragma once

#include "CoreMinimal.h"
#include "EditorUndoClient.h"
#include "GraphEditor.h"
#include "Toolkits/AssetEditorToolkit.h"

class IDetailsView;
class SFOLDDialoguePreview;
class UFOLDDialogueDefinition;
class UFOLDDialogueGraph;

class FFOLDDialogueToolkit final : public FAssetEditorToolkit, public FEditorUndoClient
{
public:
	void Open(UFOLDDialogueDefinition& Definition, EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& Host);
	virtual ~FFOLDDialogueToolkit() override;
	virtual FName GetToolkitFName() const override { return TEXT("FOLDDialogue"); }
	virtual FText GetBaseToolkitName() const override { return NSLOCTEXT("FOLD", "Dialogue", "Диалог"); }
	virtual FString GetWorldCentricTabPrefix() const override { return TEXT("FOLD "); }
	virtual FLinearColor GetWorldCentricTabColorScale() const override { return FLinearColor::Green; }
	virtual void RegisterTabSpawners(const TSharedRef<FTabManager>& Manager) override;
	virtual void UnregisterTabSpawners(const TSharedRef<FTabManager>& Manager) override;
	virtual void PostUndo(bool bSuccess) override;
	virtual void PostRedo(bool bSuccess) override { PostUndo(bSuccess); }

private:
	friend class FFOLDDialogueReplayTest;
	TWeakObjectPtr<UFOLDDialogueDefinition> Asset;
	TWeakObjectPtr<UFOLDDialogueGraph> Graph;
	TSharedPtr<IDetailsView> Details;
	TSharedPtr<SGraphEditor> Canvas;
	TSharedPtr<SFOLDDialoguePreview> Preview;

	TSharedRef<SDockTab> Spawn(const FSpawnTabArgs& Args);
	void Select(const FGraphPanelSelectionSet& Selection);
	void Refresh();
	void RemoveSelection();
	FReply DeleteSelected();
	FReply MakeEntry();
	FReply PreviewSelection();
	FReply Locate(bool bReturn);
	void Jump(FGuid Node, FGuid Reply);
	TSharedRef<SWidget> CallersMenu();
	TSharedRef<SWidget> IssuesMenu();
	FText IssuesLabel() const;
	TSharedPtr<class SEditableTextBox> QuestionBox;
	TSharedPtr<class SEditableTextBox> AnswerBox;
	TSharedPtr<class SSearchBox> Search;
	void FindLine(const FText& Query, ETextCommit::Type Commit);
	bool CanAddQuestion() const;
	bool CanMoveReply() const;
	FReply AddQuestion();
	FReply MoveReplyUp();
};
