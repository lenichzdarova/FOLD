#pragma once
#include "EnhancedInputComponent.h"
#include "PlayerController/FOLDInputComponent.h"
#include "FOLDPlayerInputHandler.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDPlayerInputHandler : public UFOLDInputComponent
{
	GENERATED_BODY()

protected:
	virtual void BindInputEvents() override;

private:
	UPROPERTY()
	UInputAction* Action;
	UPROPERTY()
	UInputAction* RequestContext;
	UPROPERTY()
	UInputAction* Cancel;
	UPROPERTY()
	UInputAction* CameraMove;
	UPROPERTY()
	UInputAction* CameraRotate;

	bool IsGameplayBlocked() const;
	void OnToggleCombat();
	void OnCursorAction(const FInputActionValue& InputValue);
	void OnCursorContext(const FInputActionValue& InputValue);
	void OnCancel(const FInputActionValue& InputValue);
	void OnCameraMove(const FInputActionValue& InputValue);
	void OnCameraRotate(const FInputActionValue& InputValue);
};
