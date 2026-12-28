#include "Items/FOLDEquipment.h"

#include "Core/FOLDGameplayTags.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"

FGameplayTag FFOLDEquipment::ActiveHand() const
{
	return bOffHand ? FOLDTags::OffHand.GetTag() : FOLDTags::MainHand.GetTag();
}

FGameplayTag FFOLDEquipment::OtherHand() const
{
	return bOffHand ? FOLDTags::MainHand.GetTag() : FOLDTags::OffHand.GetTag();
}

FGameplayTag FFOLDEquipment::SlotOf(const UFOLDItemInstance* Item) const
{
	for (const auto& Pair : Slots)
		if (Pair.Value == Item) return Pair.Key;
	return {};
}

FGameplayTag FFOLDEquipment::ResolveSlot(const UFOLDItemInstance& Item, FGameplayTag Preferred) const
{
	const auto* Type = CastChecked<UFOLDItemDefinition>(Item.GetDefinition());
	const auto* Policy = Item.Fragment<UFOLDEquipmentFragment>();
	auto Available = [&](FGameplayTag Slot)
	{
		return Slot.IsValid() && !InSlot(Slot) && (Policy ? Policy->Slots.HasTagExact(Slot) : Slot == Type->Slot);
	};
	if (Preferred.IsValid()) return Available(Preferred) ? Preferred : FGameplayTag();
	if (Available(ActiveHand())) return ActiveHand();
	if (Available(OtherHand())) return OtherHand();
	if (Policy)
	{
		for (const auto& Slot : Policy->Slots) if (Available(Slot)) return Slot;
	}
	return Available(Type->Slot) ? Type->Slot : FGameplayTag();
}
