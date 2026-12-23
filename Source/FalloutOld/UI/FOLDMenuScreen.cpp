#include "UI/FOLDMenuScreen.h"

#include "InputCoreTypes.h"

UFOLDMenuScreen::UFOLDMenuScreen(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	SetIsFocusable(true);
}

TOptional<FUIInputConfig> UFOLDMenuScreen::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, false);
}

UWidget* UFOLDMenuScreen::NativeGetDesiredFocusTarget() const
{
	if (auto* Target = Super::NativeGetDesiredFocusTarget()) return Target;
	return const_cast<UFOLDMenuScreen*>(this);
}

FReply UFOLDMenuScreen::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (bCloseOnBack && IsActivated()
		&& (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Gamepad_FaceButton_Right))
	{
		if (!Event.IsRepeat()) DeactivateWidget();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}
