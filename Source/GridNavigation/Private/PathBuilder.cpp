#include "PathBuilder.h"

#include "Algo/Reverse.h"
#include "GameFramework/Actor.h"

PathBuilder::PathBuilder(const FNavGraph* Graph, FNavPathQuery Query)
{
	Path.Query = Query;
	if (!Graph || Graph->CellSize <= 0.f) return;
	const FVector Start = Graph->ConvertVectorToCell(Query.Start);
	const FVector Goal = Graph->ConvertVectorToCell(Query.Destination);
	if (!Graph->Graph.Contains(Start) || !Graph->Graph.Contains(Goal)) return;

	const bool bActor = Query.Actor.IsValid();
	const bool bCentered = bActor && Query.IsCellOriented();
	struct FStep
	{
		FVector Cell;
		double Cost;
		double Priority;
		bool operator<(const FStep& Other) const { return Priority < Other.Priority; }
	};

	// An actor may have several valid approach cells. Use Dijkstra for that case.
	TArray<FStep> Open;
	TMap<FVector, double> Best;
	TMap<FVector, FVector> Parent;
	Best.Add(Start, 0.);
	Open.HeapPush(FStep{Start, 0., 0.});
	while (!Open.IsEmpty())
	{
		FStep Current;
		Open.HeapPop(Current);
		if (Current.Cost > Best.FindChecked(Current.Cell)) continue;
		const auto& Edges = Graph->Graph.FindChecked(Current.Cell).edges;
		const bool bApproach = bActor && Edges.Contains(Goal) &&
			(bCentered || FVector::Dist(Query.Actor->GetActorLocation(), Current.Cell) < Graph->CellSize);
		if (Current.Cell == Goal || bApproach)
		{
			for (FVector Cell = Current.Cell; ; Cell = Parent.FindChecked(Cell))
			{
				Path.PathPoints.Add(Cell);
				if (Cell == Start) break;
			}
			Algo::Reverse(Path.PathPoints);
			return;
		}
		for (const FVector& Next : Edges)
		{
			const auto* Vertex = Graph->Graph.Find(Next);
			if (!Vertex || !Vertex->bIsEmpty) continue;
			const double Cost = Current.Cost + FVector::Dist(Current.Cell, Next);
			if (const double* Previous = Best.Find(Next); Previous && *Previous <= Cost) continue;
			Best.Add(Next, Cost);
			Parent.Add(Next, Current.Cell);
			Open.HeapPush(FStep{Next, Cost, Cost + (bActor ? 0. : FVector::Dist(Next, Goal))});
		}
	}
}
