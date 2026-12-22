#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "UI/PartySidePanel/PartyView.h"
#include "UI/WidgetCharacterSheet.h"
#include "HUDBase.generated.h"

UCLASS(Blueprintable)
class FALLOUTOLD_API AHUDBase : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	UPROPERTY(BlueprintReadWrite, EditAnywhere)
	TSubclassOf<UWidgetCharacterSheet> CharacterSheet;
	UPROPERTY(BlueprintReadWrite, EditAnywhere)
	TSubclassOf<UPartyView> PartyPanel;
};
