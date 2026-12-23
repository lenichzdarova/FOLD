#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FOLDCampaignSubsystem.generated.h"

class UFOLDParty;

// Campaign identity and party persist across maps in a single game instance.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDCampaignSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	friend class UPersistentDataSubsystem;

public:
	void EnsureStarted();

	UFUNCTION(BlueprintPure, Category="Campaign")
	FGuid GetCampaignID() const { return CampaignID; }

	UFUNCTION(BlueprintPure, Category="Campaign")
	UFOLDParty* GetPlayerParty() const { return PlayerParty; }

private:
	UPROPERTY(Transient)
	FGuid CampaignID;

	UPROPERTY(Transient)
	TObjectPtr<UFOLDParty> PlayerParty;
};
