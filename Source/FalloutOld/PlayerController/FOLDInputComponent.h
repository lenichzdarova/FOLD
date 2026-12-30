#pragma once

#include "Components/ActorComponent.h"
#include "PlayerController/InputConfig.h"
#include "FOLDInputComponent.generated.h"

class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;

UCLASS(Abstract)
class FALLOUTOLD_API UFOLDInputComponent : public UActorComponent
{
	GENERATED_BODY()

protected:
	UPROPERTY()
	TObjectPtr<UEnhancedInputComponent> InputComponent;
	UPROPERTY()
	TObjectPtr<UInputConfig> Config;

public:
	void Initialize(UEnhancedInputComponent* InInputComponent, UInputConfig* InConfig);

protected:
	virtual void BindInputEvents() PURE_VIRTUAL(UFOLDInputComponent::BindInputEvents, );

	void AddLocalMapping(UInputMappingContext* Mapping);

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void ReleaseBindings();
	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> BoundSubsystem;
	TWeakObjectPtr<UInputMappingContext> BoundMapping;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> LocalMapping;
};
