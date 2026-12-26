#pragma once

#include "CoreMinimal.h"
#include "PrimaryGameLayout.h"
#include "FOLDPrimaryGameLayout.generated.h"

// CommonGame owns one root per local player, including across world changes.
UCLASS()
class FALLOUTOLD_API UFOLDPrimaryGameLayout : public UPrimaryGameLayout
{
	GENERATED_BODY()

public:
	static bool BlocksGameplay(APlayerController* Controller);
	void ClearWorldLayers();

protected:
	virtual void NativeOnInitialized() override;

private:
	void RefreshHitTesting(UCommonActivatableWidget* DisplayedWidget);
};
