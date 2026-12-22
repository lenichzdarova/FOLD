#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Core/Misc/FOLDParty.h"
#include "FOLDGameInstance.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDGameInstance : public UGameInstance
{
	GENERATED_BODY()

private:
	UPROPERTY()
	TObjectPtr<UFOLDParty> PlayerParty;

public:
	virtual void Init() override;
	UFOLDParty* GetPlayerParty() { return PlayerParty; }
};
