#include "Navigation/FOLDGridPath.h"

#include "Algo/Reverse.h"

FVector FOLDGrid::Center(const FVector& Point, double Size)
{
	check(Size > 0.);
	return FVector((FMath::FloorToDouble(Point.X / Size) + 0.5) * Size,
		(FMath::FloorToDouble(Point.Y / Size) + 0.5) * Size, Point.Z);
}

bool FOLDGrid::AcceptProjection(const FVector& Desired, const FVector& Projected, double Radius, double Height)
{
	return !Desired.ContainsNaN() && !Projected.ContainsNaN() && Radius > 0. && Height > 0.
		&& FVector::DistSquared2D(Desired, Projected) <= FMath::Square(Radius)
		&& FMath::Abs(Desired.Z - Projected.Z) <= Height;
}

double FOLDGrid::MinimumSteps(const FVector& From, const FVector& To, double Size)
{
	return FMath::Max(FMath::Abs(To.X - From.X), FMath::Abs(To.Y - From.Y)) / Size;
}

namespace
{
	void VisitNeighbors(const FVector& StartCenter, double Size, const FVector& From, FIntVector Origin,
		FOLDGrid::FStep Step, TFunctionRef<void(const FVector&, FIntVector)> Visit)
	{
		// Clockwise cardinal directions first. A diagonal requires both adjacent exits.
		constexpr int32 DX[] = {1, 0, -1, 0, 1, -1, -1, 1};
		constexpr int32 DY[] = {0, 1, 0, -1, 1, 1, -1, -1};
		bool Clear[4] = {};
		for (int32 Dir = 0; Dir < 8; ++Dir)
		{
			if (Dir >= 4 && (!Clear[Dir - 4] || !Clear[(Dir - 3) % 4])) continue;
			const int32 X = Origin.X + DX[Dir];
			const int32 Y = Origin.Y + DY[Dir];
			const FVector Desired(StartCenter.X + X * Size, StartCenter.Y + Y * Size, From.Z);
			FVector Next;
			if (!Step(From, Desired, Next) || Next.ContainsNaN()) continue;
			if (Dir < 4) Clear[Dir] = true;
			const FIntVector Key(X, Y, FMath::RoundToInt32(Next.Z - StartCenter.Z));
			Visit(Next, Key);
		}
	}
}

void FOLDGrid::FReachableArea::Begin(const FVector& StartCenter, double Size, int32 InitialSteps,
	int32 MaxSteps, int32 MaxCells)
{
	Cells.Reset();
	Visited.Reset();
	Next = 0;
	if (!FMath::IsFinite(Size) || Size <= 0. || StartCenter.ContainsNaN()
		|| MaxCells <= 0 || InitialSteps < 0 || InitialSteps > MaxSteps) return;

	CellSize = Size;
	StepLimit = MaxSteps;
	Capacity = MaxCells;
	Cells.Add({StartCenter, InitialSteps});
	Visited.Add(FIntVector(0, 0, 0));
}

void FOLDGrid::FReachableArea::Advance(int32 Budget, FStep Step)
{
	while (!IsComplete() && Budget > 0)
	{
		const FCell Current = Cells[Next++];
		if (Current.Steps >= StepLimit || Cells.Num() >= Capacity)
		{
			// Once the first outer-ring cell is reached, no further expansion is needed.
			Next = Cells.Num();
			break;
		}
		--Budget;
		const FVector Start = Cells[0].Point;
		const FIntVector Key(FMath::RoundToInt32((Current.Point.X - Start.X) / CellSize),
			FMath::RoundToInt32((Current.Point.Y - Start.Y) / CellSize), 0);
		VisitNeighbors(Start, CellSize, Current.Point, Key, Step, [&](const FVector& Point, FIntVector Neighbor)
		{
			if (Cells.Num() >= Capacity || Visited.Contains(Neighbor)) return;
			Visited.Add(Neighbor);
			Cells.Add({Point, Current.Steps + 1});
		});
	}
}

bool FOLDGrid::FindPath(const FVector& StartCenter, double Size, int32 MaxExpanded,
	FStep Step,
	TFunctionRef<bool(const FVector&)> IsGoal, TFunctionRef<double(const FVector&)> Estimate,
	TArray<FVector>& OutPoints)
{
	FPathSearch Search;
	return Search.Advance(StartCenter, Size, MaxExpanded, MaxExpanded, Step, IsGoal, Estimate, OutPoints)
		== EPathStatus::Found;
}

FOLDGrid::EPathStatus FOLDGrid::FPathSearch::Advance(const FVector& StartCenter, double Size, int32 MaxExpanded,
	int32 Budget, FStep Step, TFunctionRef<bool(const FVector&)> IsGoal,
	TFunctionRef<double(const FVector&)> Estimate, TArray<FVector>& OutPoints)
{
	OutPoints.Reset();
	if (!FMath::IsFinite(Size) || Size <= 0. || StartCenter.ContainsNaN() || MaxExpanded <= 0)
		return EPathStatus::Failed;

	if (!Nodes.IsEmpty() && Nodes[0].Point != StartCenter) return EPathStatus::Failed;
	if (Nodes.IsEmpty())
	{
		const FIntVector StartKey(0, 0, 0);
		Nodes.Add(FNode{StartCenter, StartKey, 0, 0., INDEX_NONE});
		Best.Add(StartKey, 0);
		Open.HeapPush(FEntry{0., 0., 0});
	}
	while (!Open.IsEmpty() && Expanded < MaxExpanded)
	{
		if (Budget <= 0) return EPathStatus::Searching;
		FEntry Entry;
		Open.HeapPop(Entry);
		const FNode Current = Nodes[Entry.Index]; // Nodes may grow while exploring neighbors.
		if (Best.FindChecked(Current.Key) != Entry.Index) continue;
		--Budget;
		++Expanded;
		if (IsGoal(Current.Point))
		{
			for (int32 Index = Entry.Index; Index != INDEX_NONE; Index = Nodes[Index].Parent)
				OutPoints.Add(Nodes[Index].Point);
			Algo::Reverse(OutPoints);
			return EPathStatus::Found;
		}

		VisitNeighbors(StartCenter, Size, Current.Point, Current.Key, Step, [&](const FVector& Next, FIntVector Key)
		{
			const int32 Steps = Current.Steps + 1;
			const double Distance = Current.Distance + FVector::Dist(Current.Point, Next);
			if (const int32* Prev = Best.Find(Key))
			{
				const FNode& Known = Nodes[*Prev];
				if (Known.Steps < Steps || (Known.Steps == Steps && Known.Distance <= Distance)) return;
			}
			const int32 Added = Nodes.Add(FNode{Next, Key, Steps, Distance, Entry.Index});
			Best.Add(Key, Added);
			const double Remaining = Estimate(Next);
			Open.HeapPush(FEntry{Steps + Remaining, Distance + Remaining * Size, Added});
		});
	}
	return EPathStatus::Failed;
}
