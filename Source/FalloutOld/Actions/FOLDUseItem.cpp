#include "Actions/FOLDUseItem.h"

#include "Character/FOLDCharacterInstance.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"

bool FOLDUseItem::CanTreat(const AFOLDCharacter& Actor, const AFOLDCharacter& Patient, const UFOLDItemInstance* Item)
{
	const auto* Source = Actor.CharacterExtension->GetCharacterInstance();
	if (!Source || !Source->Inventory->CanUse(Item) || Patient.Health->bDead || Patient.IsActorBeingDestroyed()
		|| !Patient.CharacterExtension->GetCharacterInstance()) return false;
	const auto* Use = Item->Fragment<UFOLDConsumableFragment>();
	if (!Use || CastChecked<UFOLDItemDefinition>(Item->GetDefinition())->bProtectedCargo || (&Actor != &Patient && !Use->bTreatOthers)
		|| !Source->Inventory->CanConsume(Cast<UFOLDItemDefinition>(Item->GetDefinition()), 1)) return false;
	const auto* ASC = Patient.GetAbilitySystemComponent();
	const auto* HP = ASC ? ASC->GetSet<UFOLDHealthSet>() : nullptr;
	if (!HP || HP->GetCurrentHealth() <= 0.f) return false;
	if (Use->Healing > 0 && HP->GetCurrentHealth() < HP->GetMaxHealth()) return true;
	for (auto Type : Use->Cures)
		if (Patient.Combat->Severity(Type)) return true;
	return !Use->Conditions.IsEmpty();
}

bool FOLDUseItem::Treat(AFOLDCharacter& Actor, AFOLDCharacter& Patient, UFOLDItemInstance* Item)
{
	if (!CanTreat(Actor, Patient, Item)) return false;
	const auto* Use = Item->Fragment<UFOLDConsumableFragment>();
	auto* ASC = CastChecked<UFOLDAbilitySystemComponent>(Actor.GetAbilitySystemComponent());
	return Actor.CharacterExtension->GetCharacterInstance()->Inventory->UseOne(Item, [&]()
	{
		if (Use->Healing > 0 && !ASC->ApplyHealthDelta(&Patient, float(Use->Healing))) return false;
		for (auto Type : Use->Cures) Patient.Combat->Cure(Type);
		for (const auto& Effect : Use->Conditions) Patient.Combat->ApplyCondition(Effect);
		return true;
	});
}
