#include "Dialogue/FOLDDialogueScreen.h"

#include "Dialogue/FOLDDialoguePanel.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> UFOLDDialogueScreen::RebuildWidget()
{
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.004f, 0.006f, 0.004f, 0.72f))
		.Padding(24.f)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
			[SAssignNew(ContentBox, SBox)]
		];
}

void UFOLDDialogueScreen::Present(const FFOLDConversationView& View, UTexture2D* Texture)
{
	Portrait = Texture;
	Choices = View.Responses;
	if (!ContentBox) return;
	const TWeakObjectPtr<UFOLDDialogueScreen> Weak(this);
	ContentBox->SetContent(FOLDDialoguePanel::Build(View, Texture,
		[Weak](FFOLDChoiceToken Token) { if (Weak.IsValid()) Weak->SelectReply(Token); },
		[Weak]() { if (Weak.IsValid()) Weak->DeactivateWidget(); }));
	if (IsActivated()) RequestRefreshFocus();
}

void UFOLDDialogueScreen::SelectReply(FFOLDChoiceToken Token)
{
	if (!IsActivated() || !GetWorld()) return;
	if (auto* System = GetWorld()->GetSubsystem<UFOLDDialogueSubsystem>()) System->Choose(Token);
}

FReply UFOLDDialogueScreen::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	static const TArray<FKey> Keys{ EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five,
		EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	const int32 Index = Keys.IndexOfByKey(Event.GetKey());
	if (Choices.IsValidIndex(Index))
	{
		if (!Event.IsRepeat() && Choices[Index].bEnabled) SelectReply(Choices[Index].Token);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}

void UFOLDDialogueScreen::NativeOnDeactivated()
{
	Choices.Reset();
	Portrait = nullptr;
	if (ContentBox) ContentBox->SetContent(SNullWidget::NullWidget);
	if (auto* System = GetWorld() ? GetWorld()->GetSubsystem<UFOLDDialogueSubsystem>() : nullptr)
	{
		System->OnScreenDeactivated(this);
	}
	Super::NativeOnDeactivated();
}

void UFOLDDialogueScreen::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	ContentBox.Reset();
}
