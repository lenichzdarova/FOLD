#include "Items/FOLDInventory.h"

#include "Character/FOLDCharacterInstance.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"

namespace
{
	bool AddMass(int64& Total, const UFOLDItemDefinition* Type, int32 Quantity, int32 Rounds)
	{
		if (!IsValid(Type) || Type->Mass < 0 || Quantity < 0 || Rounds < 0 || Quantity > Type->MaxStackSize) return false;
		const int64 Weight = int64(Type->Mass) * Quantity;
		if (Weight > MAX_int64 - Total) return false;
		Total += Weight;
		if (Rounds == 0) return true;
		const auto* Gun = Cast<UFOLDWeaponFragment>(Type->FindFragment(UFOLDWeaponFragment::StaticClass()));
		if (!Gun || !Gun->Ammunition || Gun->Ammunition->Mass < 0 || Quantity != 1 || Rounds > Gun->Capacity) return false;
		const int64 Loaded = int64(Gun->Ammunition->Mass) * Rounds;
		if (Loaded > MAX_int64 - Total) return false;
		Total += Loaded;
		return true;
	}
}

FFOLDLoad UFOLDInventory::Load(const UFOLDInventory* Other, const FFOLDStackSelection& Out, const FFOLDStackSelection& In) const
{
	FFOLDLoad Result;
	const auto* User = GetTypedOuter<UFOLDCharacterInstance>();
	if (!User || (!Other && !In.IsEmpty())) return Result;
	Result.Limit = FMath::Max<int64>(0, int64(User->ReadStats().CarryWeight)*100);
	int32 Matched = 0;
	for (const auto& Item : Stacks)
	{
		if (!Item) return Result;
		const auto* Type = Cast<UFOLDItemDefinition>(Item->GetDefinition());
		if (!AddMass(Result.Current, Type, Item->Quantity, Item->Rounds)) return Result;
		const auto* Removed = Out.Find(Item->GetInstanceID());
		if (Removed)
		{
			if (!Removed->Matches(Item->Quantity)) return Result;
			++Matched;
		}
		const int32 Remaining = Item->Quantity - (Removed ? Removed->Count : 0);
		if (Remaining && !AddMass(Result.After, Type, Remaining, Item->Rounds)) return Result;
	}
	if (Matched != Out.Num()) return Result;
	for (const auto& Line : In)
	{
		const auto* Item = Other->FindStack(Line.Key);
		if (!Item || !Line.Value.Matches(Item->Quantity)
			|| !AddMass(Result.After, Cast<UFOLDItemDefinition>(Item->GetDefinition()), Line.Value.Count, Item->Rounds)) return Result;
	}
	Result.bValid = true;
	return Result;
}

FFOLDLoad UFOLDInventory::Adding(const UFOLDItemDefinition* Type, int32 Count, int32 Rounds) const
{
	auto Result = Load();
	Result.bValid = Result.bValid && Count > 0 && AddMass(Result.After, Type, Count, Rounds);
	return Result;
}

FString FFOLDLoad::Format(int64 Units)
{
	return FString::Printf(TEXT("%lld,%02lld"), Units/100, Units%100);
}

FString FFOLDLoad::Summary() const
{
	if (!bValid) return TEXT("Состав изменился");
	return Format(Current) + (Current==After ? FString() : TEXT(" → ")+Format(After))
		+ TEXT(" / ")+Format(Limit) + (After > Limit ? TEXT("  +")+Format(After-Limit) : FString());
}
