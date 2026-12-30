#pragma once

#include "CoreMinimal.h"
#include "FOLDPartyOrder.generated.h"

UENUM(BlueprintType)
enum class EFOLDFormation : uint8
{
	Wedge, Column, Line, Spread
};

USTRUCT()
struct FALLOUTOLD_API FFOLDSubgroup
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	TArray<FGuid> Members;

	UPROPERTY(SaveGame)
	FGuid Leader;

	UPROPERTY(SaveGame)
	EFOLDFormation Formation = EFOLDFormation::Wedge;

	bool operator==(const FFOLDSubgroup&) const = default;
};

// Value snapshot. World availability is reconciled separately after actors are ready.
USTRUCT()
struct FALLOUTOLD_API FFOLDPartyOrder
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	TArray<FFOLDSubgroup> Groups;

	UPROPERTY(SaveGame)
	FGuid Active;

	int32 Index(FGuid ID) const;
	const FFOLDSubgroup* Find(FGuid ID) const;
	TArray<FGuid> Portraits() const;
	bool Matches(const TArray<FGuid>& Roster) const;
	bool HasValidLeaders(const TSet<FGuid>& Blocked) const;
	bool operator==(const FFOLDPartyOrder&) const = default;
};
