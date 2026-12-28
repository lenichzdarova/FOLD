#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "PartyViewModel.generated.h"

class UFOLDParty;

DECLARE_MULTICAST_DELEGATE(FOnPlayerPartyUpdated);
UCLASS()
class FALLOUTOLD_API UPartyViewModel : public UObject
{
	GENERATED_BODY()

private:
	UPROPERTY()
	TWeakObjectPtr<UFOLDParty> Party = nullptr;
	FDelegateHandle DelegateHandle;

public:
	TArray<FString> CharactersID;
	void SetPlayerParty(UFOLDParty* PlayerParty);
	FOnPlayerPartyUpdated OnPlayerPartyUpdated;
	virtual void BeginDestroy() override;

private:
	void OnPlayerPartyUpdate();
};
