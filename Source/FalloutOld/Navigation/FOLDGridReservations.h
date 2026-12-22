#pragma once

#include "CoreMinimal.h"

namespace FOLDGrid
{
	// A live command, not the pawn, owns the cells. An old callback cannot
	// release a replacement command's route even when both use the same pawn.
	class FReservations
	{
	public:
		bool IsBlocked(const FVector& Point, const UObject* Owner = nullptr) const;
		bool Owns(const FVector& Point, const UObject& Owner) const;
		void Reset();
		bool TryClaim(UObject& Owner, const TArray<FVector>& Route);
		void Release(UObject& Owner);
		uint32 GetRevision() const { return Revision; }

	private:
		TMap<FInt64Vector, TWeakObjectPtr<UObject>> Owners;
		uint32 Revision = 0;
	};
}
