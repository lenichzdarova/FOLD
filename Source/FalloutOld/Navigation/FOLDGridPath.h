#pragma once

#include "CoreMinimal.h"

namespace FOLDGrid
{
	// World-aligned squares. Only XY is snapped. Each edge must supply a real floor Z.
	FVector Center(const FVector& Point, double Size);
	bool AcceptProjection(const FVector& Desired, const FVector& Projected, double Radius, double Height);

	// Step checks traversal and returns a point on the correct floor. Estimate must
	// be a lower bound in cm. A zero estimate selects Dijkstra for multiple goals.
	bool FindPath(const FVector& StartCenter, double Size, int32 MaxExpanded,
		TFunctionRef<bool(const FVector&, const FVector&, FVector&)> Step,
		TFunctionRef<bool(const FVector&)> IsGoal,
		TFunctionRef<double(const FVector&)> Estimate, TArray<FVector>& OutPoints);
}
