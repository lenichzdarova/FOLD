#pragma once

#include "CoreMinimal.h"
#include "UI/FOLDMenuScreen.h"
#include "FOLDStartMenu.generated.h"

class UButton;

// A minimal front end for maps without a campaign or gameplay input.
UCLASS()
class FALLOUTOLD_API UFOLDStartMenu : public UFOLDMenuScreen
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

private:
	UFUNCTION()
	void StartGame();

	UFUNCTION()
	void QuitGame();

	UPROPERTY(Transient)
	TObjectPtr<UButton> PlayButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> QuitButton;
};
