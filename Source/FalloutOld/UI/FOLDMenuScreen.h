#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "Input/UIActionBindingHandle.h"
#include "FOLDMenuScreen.generated.h"

UCLASS(Abstract, Blueprintable)
class FALLOUTOLD_API UFOLDMenuScreen : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	explicit UFOLDMenuScreen(const FObjectInitializer& Initializer);
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	UPROPERTY(EditDefaultsOnly, Category="FOLD|UI")
	bool bCloseOnBack = true;
};
