#include "Items/FOLDLoadout.h"

#include "Character/FOLDCharacterInstance.h"
#include "Items/FOLDEconomy.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Misc/ScopeExit.h"

bool UFOLDLoadoutFragment::Initialize(UFOLDEntitySubsystem& Registry, UFOLDCharacterInstance& Character) const
{
	auto& Inventory = *Character.Inventory;
	if (!Registry.Owns(&Character) || !Inventory.Items().IsEmpty() || Character.GetRepresentation()) return false;
	TArray<UFOLDItemInstance*> Created;
	bool bComplete = false;
	ON_SCOPE_EXIT {
		if (!bComplete)
		{
			for (auto* Item : Created)
			{
				const auto Slot = Inventory.Gear().SlotOf(Item);
				if (Slot.IsValid()) Inventory.Unequip(Slot);
				if (Item->GetHolderID().IsValid()) Inventory.Detach(*Item);
				verify(Registry.ReleaseItem(Item));
			}
		}
	};

	for (const auto& Entry : Items)
	{
		auto* Item = Registry.CreateItem(Entry.Item, Entry.Quantity);
		if (!Item) return false;
		Created.Add(Item);
		const auto* Gun = Item->Fragment<UFOLDWeaponFragment>();
		if (Entry.LoadedRounds < 0 || (Entry.LoadedRounds > 0 && (Entry.Quantity != 1 || !Gun
			|| !Gun->Ammunition || !Gun->Ammunition->bAmmunition || Entry.LoadedRounds > Gun->Capacity))) return false;
		Item->Rounds = Entry.LoadedRounds;
		if (!Inventory.Add(Item)) return false;
		if (Entry.Slot.IsValid() && !Inventory.EquipIn(Item, Entry.Slot)) return false;
	}
	bComplete = true;
	return true;
}

void UFOLDDefeatRewardFragment::Grant(UFOLDCharacterInstance& Victor, UFOLDCharacterInstance& Defeated) const
{
	if (&Victor == &Defeated || Defeated.Snapshot.bRewardClaimed) return;
	Defeated.Snapshot.bRewardClaimed = true;
	if (Experience > 0) Victor.GainExperience(Experience);
	if (Loot) Loot->Roll(Victor.Inventory, int32(GetTypeHash(Defeated.GetInstanceID())));
}
