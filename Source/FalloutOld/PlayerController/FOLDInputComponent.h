#pragma once

#include "Components/ActorComponent.h"
#include "PlayerController/InputConfig.h"
#include "FOLDInputComponent.generated.h"

class UEnhancedInputComponent;

UCLASS(Abstract)
class FALLOUTOLD_API UFOLDInputComponent : public UActorComponent
{
	GENERATED_BODY()

protected:
	UPROPERTY()
	UEnhancedInputComponent* InputComponent;
	UPROPERTY()
	TObjectPtr<UInputConfig> Config;

public:
	void Initialize(UEnhancedInputComponent* InInputComponent, UInputConfig* InConfig);

protected:
	virtual void BindInputEvents(){}
	UInputAction* GetInputActionFromConfig(FGameplayTag KeyTag);

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
