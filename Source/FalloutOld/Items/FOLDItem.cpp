#include "FOLDItem.h"
#include "Components/SceneComponent.h"

UFOLDItemInstance* UFOLDItemInstance::CreateItem(UObject* Owner, UFOLDItemDefinition* InDefinition, int32 InitialQuantity)
{
	if (!IsValid(Owner) || !IsValid(InDefinition))
	{
		return nullptr;
	}

	UFOLDItemInstance* Instance = NewObject<UFOLDItemInstance>(Owner);
	Instance->Definition = InDefinition;
	return Instance->SetQuantity(InitialQuantity) ? Instance : nullptr;
}

bool UFOLDItemInstance::SetQuantity(int32 NewQuantity)
{
	if (!IsValid(Definition) || NewQuantity < 1 || NewQuantity > Definition->MaxStackSize)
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
