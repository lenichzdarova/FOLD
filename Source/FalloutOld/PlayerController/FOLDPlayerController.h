#pragma once

#include "CoreMinimal.h"
#include "CommonPlayerController.h"
#include "FOLDPlayerController.generated.h"

class APlayerView;
class UPlayerControllerConfig;

UCLASS(Blueprintable, Abstract)
class FALLOUTOLD_API AFOLDPlayerController : public ACommonPlayerController
{
	GENERATED_BODY()

public:
	AFOLDPlayerController();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(BlueprintReadWrite)
	TObjectPtr<APlayerView> PlayerView;

	UFUNCTION(BlueprintCallable)
	void Initialize(UPlayerControllerConfig* InConfig);

private:
	UPROPERTY(EditAnywhere)
	TObjectPtr<UPlayerControllerConfig> PlayerControllerConfig;
};
