#include "Dialogue/FOLDDialogueDefinition.h"

namespace FOLDDialogue
{
	// A shared subdialogue can return to different continuations. A node alone
	// cannot identify a position in the program.
	struct FPosition
	{
		FGuid Node;
		TArray<FGuid> Returns;

		bool operator==(const FPosition& Other) const
		{
			return Node == Other.Node && Returns == Other.Returns;
		}

		friend uint32 GetTypeHash(const FPosition& Position)
		{
			uint32 Hash = GetTypeHash(Position.Node);
			for (const auto& ID : Position.Returns) Hash = HashCombineFast(Hash, GetTypeHash(ID));
			return Hash;
		}
	};

	struct FFlowState
	{
		FPosition Position;
		TArray<int32> Parents;
		int32 Pending = 0;
		int32 LongestTransition = 1;
		bool bCanEnd = false;
	};

	class FFlowAnalysis
	{
	public:
		explicit FFlowAnalysis(const UFOLDDialogueDefinition& InDefinition) : Definition(InDefinition) {}

		void Run(TArray<FFOLDDialogueIssue>& Issues)
		{
			Add({Definition.Entry, {}});
			for (int32 Index = 0; Index < States.Num(); ++Index)
			{
				if (!Expand(Index, Issues)) return;
			}
			CheckEndings(Issues);
			CheckTransitions(Issues);
		}

	private:
		// Bounds on the analysis itself protect the editor against exponential call graphs.
		static constexpr int32 MaxStates = 16384;
		static constexpr int32 MaxEdges = 65536;
		const UFOLDDialogueDefinition& Definition;
		TMap<FPosition, int32> Indices;
		TArray<FFlowState> States;
		TSet<FGuid> Reachable;
		TArray<int32> Endings;
		TArray<int32> Stops;
		int32 Edges = 0;

		int32 Add(const FPosition& Position)
		{
			if (const auto* Known = Indices.Find(Position)) return *Known;
			const int32 Index = States.AddDefaulted();
			States[Index].Position = Position;
			Indices.Add(Position, Index);
			Reachable.Add(Position.Node);
			return Index;
		}

		bool Expand(int32 Index, TArray<FFOLDDialogueIssue>& Issues)
		{
			// Add may reallocate States. Keep the current stack by value.
			auto Position = States[Index].Position;
			const auto& Node = Definition.Nodes.FindChecked(Position.Node);
			const FString Label = Position.Node.ToString().Left(8) + TEXT("  ");
			TArray<FGuid> Targets;
			switch (Node.Kind)
			{
			case EFOLDDialogueKind::Call:
				if (Position.Returns.Num() >= MaxCallDepth)
				{
					Issues.Add({States[Index].Position.Node, Label + TEXT("Превышена глубина вызовов. Проверьте рекурсию.")});
					return false;
				}
				Position.Returns.Add(Node.Alternate);
				Targets.Add(Node.Next);
				break;
			case EFOLDDialogueKind::Return:
				if (Position.Returns.IsEmpty())
				{
					Issues.Add({States[Index].Position.Node, Label + TEXT("Возврат без вызова")});
					return false;
				}
				Targets.Add(Position.Returns.Pop());
				break;
			case EFOLDDialogueKind::End:
				Endings.Add(Index);
				Stops.Add(Index);
				return true;
			case EFOLDDialogueKind::Speech:
				Stops.Add(Index);
				Targets = Node.Destinations();
				break;
			case EFOLDDialogueKind::Branch:
				Targets.Add(Node.Next);
				if (!Node.Condition.Groups.IsEmpty()) Targets.Add(Node.Alternate);
				break;
			default:
				Targets = Node.Destinations();
				break;
			}

			// User input breaks an automatic chain, but still counts for reachability.
			if (Node.Kind != EFOLDDialogueKind::Speech) States[Index].Pending = Targets.Num();
			for (const auto& ID : Targets)
			{
				Position.Node = ID;
				const int32 Child = Add(Position);
				++Edges;
				if (States.Num() > MaxStates || Edges > MaxEdges)
				{
					Issues.Add({States[Index].Position.Node, Label + TEXT("Слишком много путей вызова для анализа. Разделите граф.")});
					return false;
				}
				States[Child].Parents.Add(Index);
			}
			return true;
		}

		void CheckEndings(TArray<FFOLDDialogueIssue>& Issues)
		{
			if (Endings.IsEmpty()) Issues.Add({Definition.Entry, TEXT("Нет достижимого завершения диалога")});
			for (const auto& Pair : Definition.Nodes)
			{
				if (!Reachable.Contains(Pair.Key))
					Issues.Add({Pair.Key, Pair.Key.ToString().Left(8) + TEXT("  Нет пути от входа"), true});
			}
			for (int32 Index : Endings) States[Index].bCanEnd = true;
			while (!Endings.IsEmpty())
			{
				for (int32 Parent : States[Endings.Pop()].Parents)
				{
					if (States[Parent].bCanEnd) continue;
					States[Parent].bCanEnd = true;
					Endings.Add(Parent);
				}
			}
			TSet<FGuid> Reported;
			for (const auto& State : States)
			{
				if (!State.bCanEnd && !Reported.Contains(State.Position.Node) && Definition.Nodes.FindChecked(State.Position.Node).Kind == EFOLDDialogueKind::Speech)
				{
					const FGuid ID = State.Position.Node;
					Reported.Add(ID);
					Issues.Add({ID, ID.ToString().Left(8) + TEXT("  Из этой ветки нет пути к завершению"), true});
				}
			}
		}

		void CheckTransitions(TArray<FFOLDDialogueIssue>& Issues)
		{
			// Resolve automatic predecessors only when all their paths stop.
			while (!Stops.IsEmpty())
			{
				const auto& Stop = States[Stops.Pop()];
				for (int32 Index : Stop.Parents)
				{
					auto& Parent = States[Index];
					if (!Parent.Pending) continue;
					Parent.LongestTransition = FMath::Max(Parent.LongestTransition, Stop.LongestTransition + 1);
					if (--Parent.Pending == 0) Stops.Add(Index);
				}
			}
			for (const auto& State : States)
			{
				if (State.Pending || State.LongestTransition > MaxTransitionNodes)
				{
					Issues.Add({State.Position.Node, State.Position.Node.ToString().Left(8) + (State.Pending
						? TEXT("  Путь ведёт в цикл без ввода") : TEXT("  Слишком много переходов без ввода"))});
					return;
				}
			}
		}
	};
}

void UFOLDDialogueDefinition::ValidateFlow(TArray<FFOLDDialogueIssue>& Issues) const
{
	FOLDDialogue::FFlowAnalysis(*this).Run(Issues);
}
