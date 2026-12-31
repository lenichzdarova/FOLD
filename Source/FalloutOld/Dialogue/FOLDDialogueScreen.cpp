#include "Dialogue/FOLDDialogueScreen.h"

#include "Dialogue/FOLDDialoguePanel.h"
#include "Actions/FOLDTreatment.h"
#include "GameplayActors/FOLDCharacter.h"
#include "UI/FOLDTreatmentScreen.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Widgets/SNullWidget.h"
#include "UI/FOLDRetroCanvas.h"
#include "Widgets/Layout/SBox.h"


TSharedRef<SWidget> UFOLDDialogueScreen::RebuildWidget()
{
	// CommonUI registers the screen with its input router during the base rebuild.
	Super::RebuildWidget();
	return SAssignNew(ContentBox,SBox);
}

void UFOLDDialogueScreen::Present(const FFOLDConversationView& View, UTexture2D* Texture)
{
	Portrait = Texture;
	if (Transcript.IsEmpty() || View.Step!=Current.Step)
	{
		if (!PendingReply.IsEmpty()) Transcript.Add(TEXT("› ")+PendingReply);
		Transcript.Add(View.Speaker.ToString()+TEXT("\n")+View.Line.ToString());
	}
	PendingReply.Reset();
	Current = View;
	Render();
}

void UFOLDDialogueScreen::Render()
{
	if (!ContentBox) return;
	bReview = false;
	const TWeakObjectPtr<UFOLDDialogueScreen> Weak(this);
	TFunction<void()> Treat;
	auto* Talk = GetWorld()->GetSubsystem<UFOLDDialogueSubsystem>();
	if (Talk && FOLDTreatment::Clinic(Talk->Speaker()))
	{
		Treat = [Weak]
		{
			if (!Weak.IsValid()) return;
			auto* Active = Weak->GetWorld()->GetSubsystem<UFOLDDialogueSubsystem>();
			if (!Active || !FOLDTreatment::Clinic(Active->Speaker())) return;
			FFOLDActionRequest Order;
			Order.Provider = Active->Speaker();
			UFOLDTreatmentScreen::Open(Weak->GetOwningPlayer(), Order);
		};
	}
	ContentBox->SetContent(FOLDDialoguePanel::Build(Current,Portrait,
		[Weak](FFOLDChoiceToken Token){ if (Weak.IsValid()) Weak->SelectReply(Token); },
		[Weak]{ if (Weak.IsValid()) Weak->DeactivateWidget(); },
		[Weak]{ if (Weak.IsValid()) Weak->Review(); },this,MoveTemp(Treat)));
	if (IsActivated()) RequestRefreshFocus();
}

void UFOLDDialogueScreen::Review()
{
	if (!ContentBox || !IsActivated()) return;
	bReview = true;
	FOLDRetro::FFOLDRetroCanvas C(TEXT("Review"));
	auto Rows = FOLDRetro::List();
	for (const FString& Entry : Transcript)
		FOLDRetro::Append(Rows,Entry,Entry.StartsWith(TEXT("›")) ? FOLDRetro::Gold : FOLDRetro::Green,12);
	C.Put(63,57,482,304,Rows);
	C.Arrows(562,314,Rows);
	C.RedKey(478,424,140,TEXT("ГОТОВО"),[this]{ Render(); });
	ContentBox->SetContent(C.Finish(this));
	RequestRefreshFocus();
}

void UFOLDDialogueScreen::SelectReply(FFOLDChoiceToken Token)
{
	if (!IsActivated() || !GetWorld() || bReview) return;
	const auto* Response = Current.Responses.FindByPredicate([Token](const FFOLDResponse& Row)
	{
		return Row.bEnabled && Row.Token.Session==Token.Session && Row.Token.Step==Token.Step && Row.Token.Reply==Token.Reply;
	});
	if (!Response) return;
	PendingReply = Response->Text.ToString();
	if (auto* System = GetWorld()->GetSubsystem<UFOLDDialogueSubsystem>()) System->Choose(Token);
}

FReply UFOLDDialogueScreen::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (bReview && (Event.GetKey()==EKeys::Escape || Event.GetKey()==EKeys::Gamepad_FaceButton_Right))
	{
		if (!Event.IsRepeat()) Render();
		return FReply::Handled();
	}
	static const TArray<FKey> Keys{ EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five,
		EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	const int32 Index = Keys.IndexOfByKey(Event.GetKey());
	if (!bReview && Current.Responses.IsValidIndex(Index))
	{
		if (!Event.IsRepeat() && Current.Responses[Index].bEnabled) SelectReply(Current.Responses[Index].Token);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}

void UFOLDDialogueScreen::NativeOnDeactivated()
{
	Current = {};
	Transcript.Reset();
	PendingReply.Reset();
	bReview = false;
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
