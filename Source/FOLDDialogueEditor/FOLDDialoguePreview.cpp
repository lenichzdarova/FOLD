#include "FOLDDialoguePreview.h"

#include "Dialogue/FOLDDialoguePanel.h"
#include "Engine/Texture2D.h"
#include "UObject/Script.h"
#include "IDetailsView.h"
#include "PropertyEditorModule.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SFOLDDialoguePreview::Construct(const FArguments& Args, UFOLDDialogueDefinition* Definition)
{
	Asset = Definition;
	Profile.Reset(NewObject<UFOLDDialogueProfile>());
	auto& Properties = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	FDetailsViewArgs Options;
	Options.bHideSelectionTip = true;
	Options.bAllowSearch = false;
	Options.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	Details = Properties.CreateDetailView(Options);
	Details->SetObject(Profile.Get());
	Details->OnFinishedChangingProperties().AddSPLambda(this, [this](const FPropertyChangedEvent&) { Restart(); });

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2)
		[
			SNew(SButton).Text(FText::FromString(TEXT("Предпросмотр с начала")))
			.OnClicked(this, &SFOLDDialoguePreview::ResetPreview)
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SSplitter).Orientation(Orient_Vertical)
			+ SSplitter::Slot().Value(0.48f)
			[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SAssignNew(Monitor, SBox)]]
			+ SSplitter::Slot().Value(0.2f)
			[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Report, STextBlock).AutoWrapText(true)]]
			+ SSplitter::Slot().Value(0.32f)[Details.ToSharedRef()]
		]
	];
	Restart();
}

FReply SFOLDDialoguePreview::ResetPreview()
{
	Restart();
	return FReply::Handled();
}

void SFOLDDialoguePreview::Restart(FGuid From)
{
	if (!Asset.IsValid()) return;
	Plan = {};
	Plan.State = Profile->Inputs;
	Session = {};
	TArray<FString> Errors;
	if (!Asset->Validate(Errors, Diagnostics))
	{
		Diagnostics.Append(Errors);
		Stop(TEXT("Исправьте ошибки графа"));
		return;
	}
	FEditorScriptExecutionGuard ScriptGuard;
	if (!Session.Start(*Asset.Get(), Plan, Profile->Roll, From))
	{
		Diagnostics.Append(Session.TransitionTrace);
		Stop(TEXT("Переход невозможен. Проверьте последствия и стек возврата."));
		return;
	}
	Display();
}

void SFOLDDialoguePreview::Respond(FFOLDChoiceToken Token)
{
	if (!Asset.IsValid() || Token.Session != Session.ID) return;
	FEditorScriptExecutionGuard ScriptGuard;
	if (!Session.Choose(*Asset.Get(), Token, Plan, Profile->Roll))
	{
		Report->SetText(FText::FromString(TEXT("Переход отклонён. Проверьте условия и последствия.\n")
			+ FString::Join(Session.TransitionTrace, TEXT("\n"))));
		return;
	}
	Display();
}

void SFOLDDialoguePreview::Display()
{
	auto Lines = Diagnostics;
	Lines.Append(Session.TransitionTrace);
	Lines.Add(FString::Printf(TEXT("Опыт %d   ·   Память %s   ·   Факты %s"), Plan.State.Experience,
		*Plan.State.Memory.ToStringSimple(), *Plan.State.Facts.ToStringSimple()));
	if (Session.bFinished)
	{
		Diagnostics = MoveTemp(Lines);
		Stop(StaticEnum<EFOLDDialogueExit>()->GetNameStringByValue(int64(Session.Exit)));
		return;
	}
	const auto View = Session.Describe(*Asset.Get(), Plan.State, true);
	Lines.Append(View.Diagnostics);
	Report->SetText(FText::FromString(FString::Join(Lines, TEXT("\n"))));
	const TWeakPtr<SFOLDDialoguePreview> Weak = SharedThis(this);
	Monitor->SetContent(FOLDDialoguePanel::Build(View, Asset->Portrait,
		[Weak](FFOLDChoiceToken Token) { if (auto Self = Weak.Pin()) Self->Respond(Token); },
		[Weak]() { if (auto Self = Weak.Pin()) Self->Stop(TEXT("Выход")); }));
}

void SFOLDDialoguePreview::Stop(const FString& Reason)
{
	Monitor->SetContent(SNew(STextBlock).Text(FText::FromString(Reason)).WrapTextAt(400.f));
	Report->SetText(FText::FromString(FString::Join(Diagnostics, TEXT("\n"))));
}
