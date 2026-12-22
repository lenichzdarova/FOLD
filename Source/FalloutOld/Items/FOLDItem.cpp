#include "Items/FOLDItem.h"
#include "Components/SceneComponent.h"

bool UFOLDItemInstance::SetQuantity(int32 NewQuantity)
{
	const auto* ItemDefinition = Cast<UFOLDItemDefinition>(Definition.Get());
	if ((Holder.IsValid() && Quantity == 0) || !ItemDefinition || NewQuantity < 1 || NewQuantity > ItemDefinition->MaxStackSize)
	{
		return false;
	}
	Quantity = NewQuantity;
	return true;
}

AFOLDItemActor::AFOLDItemActor()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AFOLDItemActor::SetItem(UFOLDItemInstance* InItem)
{
	Item = IsValid(InItem) ? InItem : nullptr;
	OnItemAssigned();
}
