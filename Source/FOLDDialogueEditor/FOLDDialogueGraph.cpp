#include "FOLDDialogueGraph.h"
#include "FOLDDialogueAuthoring.h"

#include "EdGraph/EdGraphPin.h"
#include "ScopedTransaction.h"

namespace
{
	using EKind = EFOLDDialogueKind;

	FString Title(EKind Kind)
	{
		switch (Kind)
		{
		case EKind::Speech: return TEXT("Реплика");
		case EKind::Branch: return TEXT("Условие");
		case EKind::Check:  return TEXT("Проверка");
		case EKind::Effect: return TEXT("Последствия");
		case EKind::Call:   return TEXT("Вызов");
		case EKind::Return: return TEXT("Возврат");
		case EKind::End:    return TEXT("Завершение");
		}
		return {};
	}

	FString ShortLine(const FText& Text)
	{
		const FString Line = Text.ToString().Replace(TEXT("\n"), TEXT(" "));
		return Line.Len() > 42 ? Line.Left(41) + TEXT("…") : Line;
	}

	FName AnswerPin(const FFOLDReply& Reply)
	{
		return FName(*Reply.ID.ToString());
	}

	const FName Input(TEXT("In"));
	const FName First(TEXT("Next"));
	const FName Second(TEXT("Alternate"));
}

FText UFOLDDialogueGraphNode::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	const auto* Graph = Cast<UFOLDDialogueGraph>(GetGraph());
	FString Label = Graph && Graph->IsEntry(NodeGuid) ? TEXT("▶  ") : TEXT("");
	Label += Title(Data.Kind) + TEXT("    ") + NodeGuid.ToString().Left(8);
	if (Data.Kind == EKind::Speech) Label += TEXT("\n") + ShortLine(Data.Text);
	if (Data.Kind == EKind::Call)
	{
		for (const auto& Output : {First,Second})
		{
			const auto* Pin = FindPin(Output,EGPD_Output);
			const auto* Dest = Pin && Pin->LinkedTo.Num()==1
				? Cast<UFOLDDialogueGraphNode>(Pin->LinkedTo[0]->GetOwningNode()) : nullptr;
			if (Dest)
			{
				Label += Output == First ? TEXT("\n→ ") : TEXT("\n↩ ");
				Label += Dest->Data.Kind == EKind::Speech ? ShortLine(Dest->Data.Text)
					: Title(Dest->Data.Kind) + TEXT(" ") + Dest->NodeGuid.ToString().Left(8);
			}
		}
	}
	if (Data.Kind == EKind::End) Label += TEXT("   ") + StaticEnum<EFOLDDialogueExit>()->GetNameStringByValue(int64(Data.Exit));
	return FText::FromString(Label);
}

FLinearColor UFOLDDialogueGraphNode::GetNodeTitleColor() const
{
	switch (Data.Kind)
	{
	case EKind::Speech: return { 0.075f, 0.27f, 0.17f };
	case EKind::Branch:
	case EKind::Check: return { 0.44f, 0.23f, 0.055f };
	case EKind::End: return { 0.38f, 0.08f, 0.05f };
	default: return { 0.12f, 0.18f, 0.32f };
	}
}

void UFOLDDialogueGraphNode::AllocateDefaultPins()
{
	// Reuse pins by identity, even after sorting or editing translated answers.
	TArray<UEdGraphPin*> Ordered;
	auto Port = [&](EEdGraphPinDirection Direction, FName Key, const FString& Label)
	{
		auto* Pin = FindPin(Key, Direction);
		if (!Pin) Pin = CreatePin(Direction, TEXT("Flow"), Key);
		Pin->bDefaultValueIsIgnored = true;
		Pin->PinFriendlyName = FText::FromString(Label);
		Ordered.Add(Pin);
	};

	Port(EGPD_Input, Input, TEXT("Вход"));
	switch (Data.Kind)
	{
	case EKind::Speech:
	{
		TSet<FGuid> Seen;
		for (auto& Reply : Data.Replies)
		{
			if (!Reply.ID.IsValid() || Seen.Contains(Reply.ID)) Reply.ID = FGuid::NewGuid();
			Seen.Add(Reply.ID);
			Port(EGPD_Output, AnswerPin(Reply), Reply.Text.IsEmptyOrWhitespace() ? TEXT("Новый ответ") : ShortLine(Reply.Text));
		}
		break;
	}
	case EKind::Branch:
		Port(EGPD_Output, First, TEXT("Да"));
		Port(EGPD_Output, Second, TEXT("Нет"));
		break;
	case EKind::Check:
		Port(EGPD_Output, First, TEXT("Успех"));
		Port(EGPD_Output, Second, TEXT("Провал"));
		break;
	case EKind::Call:
		Port(EGPD_Output, First, TEXT("Поддиалог"));
		Port(EGPD_Output, Second, TEXT("После возврата"));
		break;
	case EKind::Effect:
		Port(EGPD_Output, First, TEXT("Далее"));
		break;
	default: break;
	}

	const auto Previous = Pins;
	for (auto* Pin : Previous)
	{
		if (!Ordered.Contains(Pin))
		{
			Pin->BreakAllPinLinks();
			RemovePin(Pin);
		}
	}
	Pins = MoveTemp(Ordered);
}

FFOLDDialogueNode UFOLDDialogueGraphNode::ExportNode() const
{
	auto Target = [this](FName Key)
	{
		const auto* Pin = FindPin(Key, EGPD_Output);
		return Pin && Pin->LinkedTo.Num() == 1 ? Pin->LinkedTo[0]->GetOwningNode()->NodeGuid : FGuid();
	};

	// Only export properties used by the current instruction. Hidden fields can reference other assets.
	FFOLDDialogueNode Out;
	Out.Kind = Data.Kind;
	Out.Next = Target(First);
	Out.Alternate = Target(Second);
	switch (Data.Kind)
	{
	case EKind::Speech:
		Out.Speaker = Data.Speaker;
		Out.Text = Data.Text;
		Out.Replies = Data.Replies;
		for (auto& Reply : Out.Replies) Reply.Next = Target(AnswerPin(Reply));
		break;
	case EKind::Branch: Out.Condition = Data.Condition; break;
	case EKind::Check:
		Out.Chance = Data.Chance;
		Out.Difficulty = Data.Difficulty;
		break;
	case EKind::Effect: Out.Effects = Data.Effects; break;
	case EKind::End:
		Out.Exit = Data.Exit;
		if (Data.Exit == EFOLDDialogueExit::Combat) Out.Roster = Data.Roster;
		break;
	default: break;
	}
	return Out;
}

void UFOLDDialogueGraphNode::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	if (auto* Graph = Cast<UFOLDDialogueGraph>(GetGraph()))
	{
		AllocateDefaultPins();
		Graph->Compile();
		Graph->NotifyGraphChanged();
	}
}

void UFOLDDialogueGraphNode::NodeConnectionListChanged()
{
	Super::NodeConnectionListChanged();
	if (auto* Graph = Cast<UFOLDDialogueGraph>(GetGraph())) Graph->Compile();
}

UFOLDDialogueGraphNode* UFOLDDialogueGraph::Insert(const FFOLDDialogueNode& Data, FVector2f Location,
	bool bSelect, FGuid ID)
{
	Modify();
	auto* Node = NewObject<UFOLDDialogueGraphNode>(this, NAME_None, RF_Transactional);
	Node->NodeGuid = ID;
	Node->NodePosX = FMath::RoundToInt(Location.X);
	Node->NodePosY = FMath::RoundToInt(Location.Y);
	Node->Data = Data;
	Node->AllocateDefaultPins();
	AddNode(Node, true, bSelect);
	return Node;
}

void FOLDDialogue::CreateGraph(UFOLDDialogueDefinition& Definition)
{
	check(!Definition.EditorGraph);
	UFOLDDialogueGraph::Open(Definition);
}

UFOLDDialogueGraph* UFOLDDialogueGraph::Open(UFOLDDialogueDefinition& Asset)
{
	if (auto* Graph = Cast<UFOLDDialogueGraph>(Asset.EditorGraph)) return Graph;
	Asset.Modify();
	auto* Graph = NewObject<UFOLDDialogueGraph>(&Asset, NAME_None, RF_Transactional);
	Graph->Schema = UFOLDDialogueSchema::StaticClass();
	Asset.EditorGraph = Graph;
	if (Asset.Nodes.IsEmpty())
	{
		Asset.Entry = FGuid::NewGuid();
		const auto End = FGuid::NewGuid();
		auto& Start = Asset.Nodes.Add(Asset.Entry);
		auto& Answer = Start.Replies.AddDefaulted_GetRef();
		Answer.ID = FGuid::NewGuid();
		Answer.Next = End;
		Asset.Nodes.Add(End).Kind = EKind::End;
	}
	Graph->Import(Asset);
	return Graph;
}

void UFOLDDialogueGraph::Import(const UFOLDDialogueDefinition& Asset)
{
	EntryID = Asset.Entry;
	TMap<FGuid, UFOLDDialogueGraphNode*> Placed;
	TArray<FGuid> Queue{ EntryID };
	TMap<FGuid, int32> Depth;
	TMap<int32, int32> Rows;
	for (int32 Index = 0; Index < Queue.Num() || Placed.Num() < Asset.Nodes.Num(); ++Index)
	{
		if (Index == Queue.Num())
		{
			for (const auto& Pair : Asset.Nodes)
				if (!Placed.Contains(Pair.Key)) Queue.Add(Pair.Key);
		}
		const auto ID = Queue[Index];
		const auto* Data = Asset.Nodes.Find(ID);
		if (!Data || Placed.Contains(ID)) continue;
		const int32 Column = Depth.FindRef(ID);
		// A fixed row height overlaps long lists of response pins.
		int32& Top = Rows.FindOrAdd(Column);
		Placed.Add(ID, Insert(*Data, FVector2f(Column * 540.f, float(Top)), false, ID));
		Top += FMath::Max(320, 160 + 32 * Data->Replies.Num());
		for (const FGuid Target : Data->Destinations())
		{
			if (!Depth.Contains(Target)) Depth.Add(Target, Column + 1);
			Queue.Add(Target);
		}
	}

	for (const auto& Pair : Placed)
	{
		const auto Link = [&](FName Port, FGuid ID)
		{
			auto* Source = Pair.Value->FindPin(Port, EGPD_Output);
			auto* Target = Placed.FindRef(ID);
			if (Source && Target) Source->MakeLinkTo(Target->FindPin(Input, EGPD_Input));
		};
		const auto& Data = Pair.Value->Data;
		Link(First, Data.Next);
		Link(Second, Data.Alternate);
		for (const auto& Reply : Data.Replies) Link(AnswerPin(Reply), Reply.Next);
	}
	Compile();
	NotifyGraphChanged();
}

void UFOLDDialogueGraph::Compile()
{
	auto* Asset = GetTypedOuter<UFOLDDialogueDefinition>();
	if (!Asset) return;
	Asset->Modify();
	Asset->Entry = EntryID;
	Asset->Nodes.Reset();
	for (const auto& Item : Nodes)
	{
		if (auto* Node = Cast<UFOLDDialogueGraphNode>(Item))
			Asset->Nodes.Add(Node->NodeGuid, Node->ExportNode());
	}
	OnCompiled.Broadcast();
}

TArray<FGuid> UFOLDDialogueGraph::FindCallers(FGuid Topic) const
{
	TArray<FGuid> Result;
	const auto* Asset = GetTypedOuter<UFOLDDialogueDefinition>();
	if (!Asset || !Topic.IsValid()) return Result;
	for (const auto& Pair : Asset->Nodes)
	{
		if (Pair.Value.Kind == EKind::Call && Pair.Value.Next == Topic)
			Result.Add(Pair.Key);
	}
	Result.Sort();
	return Result;
}

UFOLDDialogueGraphNode* UFOLDDialogueGraph::FindNextLine(const FString& Query, const UEdGraphNode* After) const
{
	const FString Needle = Query.TrimStartAndEnd();
	if (Needle.IsEmpty()) return nullptr;

	const int32 Start = Nodes.IndexOfByPredicate([After](const UEdGraphNode* Node) { return Node == After; }) + 1;
	for (int32 Offset = 0; Offset < Nodes.Num(); ++Offset)
	{
		auto* Node = Cast<UFOLDDialogueGraphNode>(Nodes[(Start + Offset) % Nodes.Num()]);
		if (!Node) continue;
		if (Node->NodeGuid.ToString().StartsWith(Needle)
			|| Node->NodeGuid.ToString(EGuidFormats::DigitsWithHyphens).Equals(Needle, ESearchCase::IgnoreCase))
			return Node;
		const auto& Line = Node->Data;
		if (Line.Kind != EKind::Speech) continue;
		if (Line.Text.ToString().Contains(Needle)) return Node;
		for (const auto& Reply : Line.Replies)
			if (Reply.Text.ToString().Contains(Needle) || Reply.ID.ToString().StartsWith(Needle)) return Node;
	}
	return nullptr;
}

UFOLDDialogueGraphNode* UFOLDDialogueGraph::AddQuestion(UFOLDDialogueGraphNode& Parent,
	const FText& Question, const FText& Answer)
{
	if (Parent.GetGraph() != this || Parent.Data.Kind != EKind::Speech
		|| Question.IsEmptyOrWhitespace() || Answer.IsEmptyOrWhitespace()) return nullptr;

	// Leave existing links and answer IDs intact. A local round trip does
	// not consume the continuation of an enclosing Call.
	FVector2f Location(Parent.NodePosX + 470.f, Parent.NodePosY);
	while (Nodes.ContainsByPredicate([&Location](const UEdGraphNode* Node)
	{
		return Node && FMath::Abs(Node->NodePosX - Location.X) < 450
			&& FMath::Abs(Node->NodePosY - Location.Y) < 250;
	})) Location.Y += 320.f;
	Modify();
	Parent.Modify();
	FFOLDDialogueNode Line;
	Line.Kind = EKind::Speech;
	Line.Text = Answer;
	Line.Speaker = Parent.Data.Speaker;
	auto& Back = Line.Replies.AddDefaulted_GetRef();
	Back.ID = FGuid::NewGuid();
	Back.Text = NSLOCTEXT("FOLD","ResumeTopic","Вернёмся к разговору.");
	auto* Target = Insert(Line,Location,false);
	auto& Reply = Parent.Data.Replies.AddDefaulted_GetRef();
	Reply.ID = FGuid::NewGuid();
	Reply.Text = Question;
	Parent.AllocateDefaultPins();
	Parent.FindPinChecked(AnswerPin(Reply),EGPD_Output)->MakeLinkTo(Target->FindPinChecked(Input,EGPD_Input));
	Target->FindPinChecked(AnswerPin(Back),EGPD_Output)->MakeLinkTo(Parent.FindPinChecked(Input,EGPD_Input));
	Compile();
	NotifyGraphChanged();
	return Target;
}

void UFOLDDialogueGraph::SetEntry(FGuid ID)
{
	Modify();
	EntryID = ID;
	Compile();
	NotifyGraphChanged();
}

namespace
{
	struct FAddDialogueNode final : FEdGraphSchemaAction
	{
		explicit FAddDialogueNode(EKind InKind)
			: FEdGraphSchemaAction(FText::GetEmpty(), FText::FromString(Title(InKind)), FText::GetEmpty(), 0)
			, Kind(InKind) {}

		virtual UEdGraphNode* PerformAction(UEdGraph* Parent, UEdGraphPin* From,
			const FVector2f& Location, bool bSelect) override
		{
			const FScopedTransaction Transaction(NSLOCTEXT("FOLD", "NewDialogueNode", "Добавить узел"));
			auto* Graph = CastChecked<UFOLDDialogueGraph>(Parent);
			FFOLDDialogueNode Data;
			Data.Kind = Kind;
			if (Kind == EKind::Speech) Data.Replies.AddDefaulted();
			if (Kind == EKind::Check) Data.Chance.Source = EFOLDValue::Skill;
			auto* Node = Graph->Insert(Data, Location, bSelect);
			if (From && From->Direction == EGPD_Output)
				Graph->GetSchema()->TryCreateConnection(From, Node->FindPin(Input, EGPD_Input));
			Graph->Compile();
			return Node;
		}

		EKind Kind;
	};
}

void UFOLDDialogueSchema::GetGraphContextActions(FGraphContextMenuBuilder& Builder) const
{
	for (auto Kind : { EKind::Speech, EKind::Branch, EKind::Check, EKind::Effect,
		EKind::Call, EKind::Return, EKind::End })
		Builder.AddAction(MakeShared<FAddDialogueNode>(Kind));
}

const FPinConnectionResponse UFOLDDialogueSchema::CanCreateConnection(const UEdGraphPin* A, const UEdGraphPin* B) const
{
	if (!A || !B || A->Direction == B->Direction || A->GetOwningNode()->GetGraph() != B->GetOwningNode()->GetGraph())
		return FPinConnectionResponse(CONNECT_RESPONSE_DISALLOW, FText::GetEmpty());

	const bool bFirstOut = A->Direction == EGPD_Output;
	const auto* Output = bFirstOut ? A : B;
	const auto Response = bFirstOut ? CONNECT_RESPONSE_BREAK_OTHERS_A : CONNECT_RESPONSE_BREAK_OTHERS_B;
	return FPinConnectionResponse(Output->LinkedTo.IsEmpty() ? CONNECT_RESPONSE_MAKE : Response, FText::GetEmpty());
}

FLinearColor UFOLDDialogueSchema::GetPinTypeColor(const FEdGraphPinType& PinType) const
{
	return { 0.53f, 0.83f, 0.38f };
}
