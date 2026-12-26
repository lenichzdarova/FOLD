#pragma once

#include "CoreMinimal.h"

namespace FOLDGrid
{
	// World-aligned squares. Only XY is snapped. Each edge must supply a real floor Z.
	FVector Center(const FVector& Point, double Size);
	bool AcceptProjection(const FVector& Desired, const FVector& Projected, double Radius, double Height);

	using FStep = TFunctionRef<bool(const FVector&, const FVector&, FVector&)>;

	// A pending destination also blocks later participants' direct approaches.
	struct FPlacementClaim
	{
		FVector Location;
		float Radius;
		float HalfHeight;

		bool Blocks(const FVector& Start, const FPlacementClaim& Destination) const;
	};

	// Entry is a single direct displacement. Probe supplies floor and collision checks.
	bool FindNearestCenter(const FVector& Feet, double Size, int32 Rings, FStep Probe, FVector& Out);

	// Each move to a neighboring square costs one step, including diagonals.
	// Use a lower bound in steps. Zero selects Dijkstra for multiple goals.
	double MinimumSteps(const FVector& From, const FVector& To, double Size);
	bool FindPath(const FVector& StartCenter, double Size, int32 MaxExpanded, FStep Step,
		TFunctionRef<bool(const FVector&)> IsGoal,
		TFunctionRef<double(const FVector&)> Estimate, TArray<FVector>& OutPoints);

	enum class EPathStatus : uint8 { Searching, Found, Failed };

	// A preview can yield between expansions. Discard this state if the query changes.
	class FPathSearch
	{
	public:
		EPathStatus Advance(const FVector& StartCenter, double Size, int32 MaxExpanded, int32 Budget,
			FStep Step, TFunctionRef<bool(const FVector&)> IsGoal, TFunctionRef<double(const FVector&)> Estimate,
			TArray<FVector>& OutPoints);

	private:
		struct FNode
		{
			FVector Point;
			FIntVector Key;
			int32 Steps;
			double Distance;
			int32 Parent;
		};
		struct FEntry
		{
			double Priority;
			double Distance;
			int32 Index;
			bool operator<(const FEntry& Other) const
			{
				if (Priority != Other.Priority) return Priority < Other.Priority;
				return Distance == Other.Distance ? Index < Other.Index : Distance < Other.Distance;
			}
		};

		// Index relative to the starting square. Keep stacked floors distinct to the cm.
		TMap<FIntVector, int32> Best;
		TArray<FNode> Nodes;
		TArray<FEntry> Open;
		int32 Expanded = 0;
	};

	struct FCell
	{
		FVector Point;
		int32 Steps;
	};

	// Uniform-cost flood. Only plain values survive between frames, never world queries.
	class FReachableArea
	{
	public:
		void Begin(const FVector& StartCenter, double Size, int32 InitialSteps, int32 MaxSteps, int32 MaxCells);
		void Advance(int32 Budget, FStep Step);
		bool IsComplete() const { return Next >= Cells.Num(); }
		const TArray<FCell>& GetCells() const { return Cells; }

	private:
		TArray<FCell> Cells;
		TSet<FIntVector> Visited;
		double CellSize = 0.;
		int32 Next = 0;
		int32 StepLimit = 0;
		int32 Capacity = 0;
	};
}
