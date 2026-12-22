#include "Character/FOLDCharacterInstance.h"

#include "AbilitySystemComponent.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "Items/FOLDItem.h"

void UFOLDCharacterInstance::Capture(const UAbilitySystemComponent& ASC)
{
	Snapshot.MaxHealth = ASC.GetNumericAttributeBase(UFOLDHealthSet::GetMaxHealthAttribute());
	Snapshot.Health = ASC.GetNumericAttributeBase(UFOLDHealthSet::GetCurrentHealthAttribute());
	Snapshot.MaxActionPoints = ASC.GetNumericAttributeBase(UFOLDActionPointSet::GetMaxPointsAttribute());
	Snapshot.ActionPoints = ASC.GetNumericAttributeBase(UFOLDActionPointSet::GetCurrentPointsAttribute());
}

void UFOLDCharacterInstance::Apply(UAbilitySystemComponent& ASC) const
{
	ASC.SetNumericAttributeBase(UFOLDHealthSet::GetMaxHealthAttribute(), Snapshot.MaxHealth);
	ASC.SetNumericAttributeBase(UFOLDHealthSet::GetCurrentHealthAttribute(), Snapshot.Health);
	ASC.SetNumericAttributeBase(UFOLDActionPointSet::GetMaxPointsAttribute(), Snapshot.MaxActionPoints);
	ASC.SetNumericAttributeBase(UFOLDActionPointSet::GetCurrentPointsAttribute(), Snapshot.ActionPoints);
}

bool UFOLDCharacterInstance::AddItem(UFOLDItemInstance* Item)
{
	auto* Registry = GetTypedOuter<UFOLDEntitySubsystem>();
	if (!Registry || Registry->FindCharacter(InstanceID) != this || !IsValid(Item) || Registry->FindEntity(Item->InstanceID) != Item || Item->Holder.IsValid()) return false;
	Item->Holder = InstanceID;
	Inventory.Add(Item);
	return true;
}
