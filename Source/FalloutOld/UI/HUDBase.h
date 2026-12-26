#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "HUDBase.generated.h"

class UPartyView;
class UWidgetCharacterSheet;

// Serialized parent of the prototype BP_HUD. New scenarios use AFOLDHUD.
UCLASS(Blueprintable)
class FALLOUTOLD_API AHUDBase : public AHUD
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadWrite, EditAnywhere)
	TSubclassOf<UWidgetCharacterSheet> CharacterSheet;

	UPROPERTY(BlueprintReadWrite, EditAnywhere)
	TSubclassOf<UPartyView> PartyPanel;
};
