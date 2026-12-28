#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "FOLDCampaignSettings.generated.h"

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="FOLD Campaign"))
class FALLOUTOLD_API UFOLDCampaignSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Set to zero to advance time only through explicit actions.
	UPROPERTY(Config, EditAnywhere, Category="Simulation", meta=(ClampMin="0"))
	float SecondsPerMinute = 6.f;

	UPROPERTY(Config, EditAnywhere, Category="Simulation", meta=(ClampMin="0", ClampMax="100"))
	int32 TheftPenalty = 15;

	UPROPERTY(Config, EditAnywhere, Category="Save")
	FString QuickSlotName = TEXT("Quick");

	virtual void PostInitProperties() override;
};
