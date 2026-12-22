#include "Navigation/FOLDGridReservations.h"

namespace
{
	// Points are already snapped to world-space centers. Match the solver's
	// centimeter floor precision without merging vertically stacked cells.
	FInt64Vector ReservationKey(const FVector& Point)
	{
		return FInt64Vector(FMath::RoundToInt64(Point.X), FMath::RoundToInt64(Point.Y), FMath::RoundToInt64(Point.Z));
	}
}

bool FOLDGrid::FReservations::IsBlocked(const FVector& Point, const UObject* Owner) const
{
	const auto* Existing = Owners.Find(ReservationKey(Point));
	return Existing && Existing->IsValid() && Existing->Get() != Owner;
}

bool FOLDGrid::FReservations::Owns(const FVector& Point, const UObject& Owner) const
{
	const auto* Existing = Owners.Find(ReservationKey(Point));
	return Existing && Existing->Get() == &Owner;
}

void FOLDGrid::FReservations::Reset()
{
	Owners.Reset();
	++Revision;
}

bool FOLDGrid::FReservations::TryClaim(UObject& Owner, const TArray<FVector>& Route)
{
	if (!IsValid(&Owner) || Route.IsEmpty()) return false;
	for (const FVector& Point : Route)
	{
		if (Point.ContainsNaN() || IsBlocked(Point, &Owner)) return false;
	}
	// The check and the write run on the game thread without external callbacks.
	for (const FVector& Point : Route) Owners.Add(ReservationKey(Point), &Owner);
	++Revision;
	return true;
}

void FOLDGrid::FReservations::Release(UObject& Owner)
{
	const int32 Before = Owners.Num();
	for (auto It = Owners.CreateIterator(); It; ++It)
	{
		if (!It.Value().IsValid() || It.Value().Get() == &Owner) It.RemoveCurrent();
	}
	if (Before != Owners.Num()) ++Revision;
}
