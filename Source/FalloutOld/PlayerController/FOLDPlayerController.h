#pragma once

#include "CoreMinimal.h"
#include "Contracts/FOLDInteractionView.h"
#include "CommonPlayerController.h"
#include "FOLDPlayerController.generated.h"

class APlayerView;
class UPlayerControllerConfig;

UCLASS(Blueprintable)
class FALLOUTOLD_API AFOLDPlayerController : public ACommonPlayerController, public IFOLDInteractionView
{
	GENERATED_BODY()

public:
	AFOLDPlayerController();

	virtual bool IsInteractionBlocked() override;
	virtual bool RequestExchange(AFOLDCharacter& Actor, AActor& Target, bool bTrade) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(BlueprintReadWrite)
	TObjectPtr<APlayerView> PlayerView;

private:
	void InitializeControls(const UPlayerControllerConfig& Config);
};
