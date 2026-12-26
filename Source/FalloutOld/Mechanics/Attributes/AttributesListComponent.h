#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mechanics/Attributes/AttributeListConfig.h"
#include "AttributesListComponent.generated.h"

// Serialized by TestVillageEntrance. Runtime values belong to UFOLDCharacterInstance.
UCLASS(NotBlueprintable)
class FALLOUTOLD_API UAttributesListComponent : public UActorComponent
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UAttributeListConfig> Config;
};
