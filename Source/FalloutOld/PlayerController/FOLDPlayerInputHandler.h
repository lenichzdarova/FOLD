#pragma once
#include "InputActionValue.h"
#include "PlayerController/FOLDInputComponent.h"
#include "FOLDPlayerInputHandler.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDPlayerInputHandler : public UFOLDInputComponent
{
	GENERATED_BODY()

protected:
	virtual void BindInputEvents() override;

private:
	class AFOLDPlayerView* GetCamera() const;
	bool IsGameplayBlocked() const;
	void OnToggleCombat();
	void PartyCommand(int32 Index);
	void OnCursorAction(const FInputActionValue& InputValue);
	void OnCursorContext(const FInputActionValue& InputValue);
	void OnCancel(const FInputActionValue& InputValue);
	void OnCameraMove(const FInputActionValue& InputValue);
	void OnCameraRotate(const FInputActionValue& InputValue);
};
