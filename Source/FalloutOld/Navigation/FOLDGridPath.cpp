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

bool FOLDGrid::FindPath(const FVector& StartCenter, double Size, int32 MaxExpanded,
	TFunctionRef<bool(const FVector&, const FVector&, FVector&)> Step,
	TFunctionRef<bool(const FVector&)> IsGoal, TFunctionRef<double(const FVector&)> Estimate,
	TArray<FVector>& OutPoints)
{
	OutPoints.Reset();
	if (!FMath::IsFinite(Size) || Size <= 0. || StartCenter.ContainsNaN() || MaxExpanded <= 0) return false;

	struct FNode
	{
		FVector Point;
		FIntVector Key;
		double Cost;
		int32 Parent;
	};
	struct FEntry
	{
		double Priority;
		int32 Index;
		bool operator<(const FEntry& Other) const
		{
			return Priority == Other.Priority ? Index < Other.Index : Priority < Other.Priority;
		}
	};

	// Index relative to the starting square. Keep stacked floors distinct to the cm.
	TMap<FIntVector, int32> Best;
	TArray<FNode> Nodes;
	TArray<FEntry> Open;
	const FIntVector StartKey(0, 0, 0);
	Nodes.Add(FNode{StartCenter, StartKey, 0., INDEX_NONE});
	Best.Add(StartKey, 0);
	Open.HeapPush(FEntry{0., 0});

	int32 Expanded = 0;
	while (!Open.IsEmpty() && Expanded < MaxExpanded)
	{
		FEntry Entry;
		Open.HeapPop(Entry);
		const FNode Current = Nodes[Entry.Index]; // Nodes may grow while exploring neighbors.
		if (Best.FindChecked(Current.Key) != Entry.Index) continue;
		++Expanded;
		if (IsGoal(Current.Point))
		{
			for (int32 Index = Entry.Index; Index != INDEX_NONE; Index = Nodes[Index].Parent)
				OutPoints.Add(Nodes[Index].Point);
			Algo::Reverse(OutPoints);
			return true;
		}

		// Clockwise cardinal directions first. A diagonal requires both adjacent exits.
		constexpr int32 DX[] = {1, 0, -1, 0, 1, -1, -1, 1};
		constexpr int32 DY[] = {0, 1, 0, -1, 1, 1, -1, -1};
		bool Clear[4] = {};
		for (int32 Dir = 0; Dir < 8; ++Dir)
		{
			if (Dir >= 4 && (!Clear[Dir - 4] || !Clear[(Dir - 3) % 4])) continue;
			const int32 X = Current.Key.X + DX[Dir];
			const int32 Y = Current.Key.Y + DY[Dir];
			const FVector Desired(StartCenter.X + X * Size, StartCenter.Y + Y * Size, Current.Point.Z);
			FVector Next;
			if (!Step(Current.Point, Desired, Next) || Next.ContainsNaN()) continue;
			if (Dir < 4) Clear[Dir] = true;
			const FIntVector Key(X, Y, FMath::RoundToInt(Next.Z - StartCenter.Z));
			const double Cost = Current.Cost + FVector::Dist(Current.Point, Next);
			if (const int32* Prev = Best.Find(Key); Prev && Nodes[*Prev].Cost <= Cost) continue;
			const int32 Added = Nodes.Add(FNode{Next, Key, Cost, Entry.Index});
			Best.Add(Key, Added);
			Open.HeapPush(FEntry{Cost + Estimate(Next), Added});
		}
	}
	return false;
}
