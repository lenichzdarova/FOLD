#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mechanics/Skills/SkillListConfig.h"
#include "SkillListComponent.generated.h"

// Serialized by TestVillageEntrance. Runtime values belong to UFOLDCharacterInstance.
UCLASS(NotBlueprintable)
class FALLOUTOLD_API USkillListComponent : public UActorComponent
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<USkillListConfig> Config;
};
