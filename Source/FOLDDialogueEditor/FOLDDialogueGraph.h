#pragma once

#include "CoreMinimal.h"
#include "Dialogue/FOLDDialogueDefinition.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphSchema.h"
#include "FOLDDialogueGraph.generated.h"

UCLASS()
class UFOLDDialogueGraphNode : public UEdGraphNode
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="Dialogue", meta=(ShowOnlyInnerProperties))
	FFOLDDialogueNode Data;

	virtual void AllocateDefaultPins() override;
	virtual void NodeConnectionListChanged() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FLinearColor GetNodeTitleColor() const override;

	FFOLDDialogueNode ExportNode() const;
};

UCLASS()
class UFOLDDialogueGraph : public UEdGraph
{
	GENERATED_BODY()

public:
	static UFOLDDialogueGraph* Open(UFOLDDialogueDefinition& Asset);
	UFOLDDialogueGraphNode* Insert(const FFOLDDialogueNode& Data, FVector2f Location,
		bool bSelect, FGuid ID = FGuid::NewGuid());
	FSimpleMulticastDelegate OnCompiled;
	void Compile();
	void SetEntry(FGuid ID);
	TArray<FGuid> FindCallers(FGuid Topic) const;
	UFOLDDialogueGraphNode* FindNextLine(const FString& Query, const UEdGraphNode* After) const;
	UFOLDDialogueGraphNode* AddQuestion(UFOLDDialogueGraphNode& Parent, const FText& Question, const FText& Answer);
	bool IsEntry(FGuid ID) const { return EntryID == ID; }

private:
	UPROPERTY()
	FGuid EntryID;

	void Import(const UFOLDDialogueDefinition& Asset);
};

UCLASS()
class UFOLDDialogueSchema : public UEdGraphSchema
{
	GENERATED_BODY()

public:
	virtual void GetGraphContextActions(FGraphContextMenuBuilder& Builder) const override;
	virtual const FPinConnectionResponse CanCreateConnection(const UEdGraphPin* A, const UEdGraphPin* B) const override;
	virtual FLinearColor GetPinTypeColor(const FEdGraphPinType& PinType) const override;
};
