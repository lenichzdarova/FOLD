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

UFOLDCharacterInstance::UFOLDCharacterInstance()
{
	Inventory = CreateDefaultSubobject<UFOLDInventory>(TEXT("Inventory"));
}

bool UFOLDCharacterInstance::AddItem(UFOLDItemInstance* Item)
{
	return Inventory->Add(Item);
}

int64 UFOLDCharacterInstance::CountItems(const UFOLDItemDefinition* ItemType) const
{
	return Inventory->Count(ItemType);
}

bool UFOLDCharacterInstance::ConsumeItems(UFOLDItemDefinition* ItemType, int64 Amount)
{
	return Inventory->Consume(ItemType, Amount);
}
