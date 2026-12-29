#include "FOLDDialoguePreview.h"

#include "Dialogue/FOLDDialoguePanel.h"
#include "Combat/FOLDEncounterRoster.h"
#include "Character/FOLDProgressionSettings.h"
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
	Profile->Inputs.Advancement = GetDefault<UFOLDProgressionSettings>()->Advancement;
	auto& Properties = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	FDetailsViewArgs Options;
	Options.bHideSelectionTip = true;
	Options.bAllowSearch = false;
	Options.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	Details = Properties.CreateDetailView(Options);
	Details->SetObject(Profile.Get());
	Details->OnFinishedChangingProperties().AddSPLambda(this, [this](const FPropertyChangedEvent&) { Restart(StartNode); });

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SButton).Text(FText::FromString(TEXT("Сбросить к профилю")))
				.OnClicked(this, &SFOLDDialoguePreview::ResetPreview)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SButton).Text(FText::FromString(TEXT("Повторная встреча")))
				.ToolTipText(FText::FromString(TEXT("Начать с точки входа, сохранив память и последствия симуляции")))
				.IsEnabled(this, &SFOLDDialoguePreview::CanRepeat)
				.OnClicked(this, &SFOLDDialoguePreview::RepeatPreview)
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SSplitter).Orientation(Orient_Vertical)
			+ SSplitter::Slot().Value(0.48f)
			[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
				[SAssignNew(Monitor, SBox)]]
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

FReply SFOLDDialoguePreview::RepeatPreview()
{
	Encounters.Add(Path.Num());
	auto Inputs = Plan.State;
	Inputs.Local.Reset();
	if (BeginPreview(FGuid(), MoveTemp(Inputs))) Display();
	return FReply::Handled();
}

void SFOLDDialoguePreview::Restart(FGuid From)
{
	Path.Reset();
	Encounters.Reset();
	StartNode = From;
	if (BeginPreview(From, Profile->Inputs)) Display();
}

void SFOLDDialoguePreview::Recompile()
{
	if (!Asset.IsValid()) return;
	// Keep the initial selection and all meetings across incomplete edits.
	if (!BeginPreview(StartNode, Profile->Inputs)) return;
	FEditorScriptExecutionGuard ScriptGuard;
	int32 NextMeeting = 0;
	for (int32 Index = 0; Index <= Path.Num(); ++Index)
	{
		while (Encounters.IsValidIndex(NextMeeting) && Encounters[NextMeeting] == Index)
		{
			++NextMeeting;
			Plan.State.Local.Reset();
			auto Previous = MoveTemp(Plan.State);
			Plan = {};
			Plan.State = MoveTemp(Previous);
			if (!Session.Start(*Asset.Get(),Plan,Profile->Roll))
			{
				Stop(TEXT("Не удалось повторить встречу"));
				return;
			}
		}
		if (Index == Path.Num()) break;
		if (!Session.Choose(*Asset.Get(), {Session.ID,Session.Step,Path[Index]}, Plan, Profile->Roll))
		{
			Diagnostics.Insert(FString::Printf(TEXT("Шаг %d · ответ %s больше недоступен"),
				Index + 1, *Path[Index].ToString().Left(8)), 0);
			Path.SetNum(Index);
			Encounters.SetNum(NextMeeting);
			break;
		}
	}
	Display();
}

bool SFOLDDialoguePreview::BeginPreview(FGuid From, FFOLDRuleContext Inputs)
{
	if (!Asset.IsValid()) return false;
	Diagnostics.Reset();
	Plan = {};
	Plan.State = MoveTemp(Inputs);
	Session = {};
	Issues = Asset->CollectIssues();
	bool bHasErrors = false;
	for (const auto& Issue : Issues)
	{
		Diagnostics.Add(Issue.Message);
		bHasErrors |= !Issue.bWarning;
	}
	if (bHasErrors)
	{
		Stop(TEXT("Исправьте ошибки графа"));
		return false;
	}
	FEditorScriptExecutionGuard ScriptGuard;
	if (!Session.Start(*Asset.Get(), Plan, Profile->Roll, From))
	{
		Diagnostics.Append(Session.TransitionTrace);
		Stop(TEXT("Переход невозможен. Проверьте последствия и стек возврата."));
		return false;
	}
	return true;
}

void SFOLDDialoguePreview::Respond(FFOLDChoiceToken Token)
{
	if (!Asset.IsValid() || Token.Session != Session.ID || Token.Step != Session.Step) return;
	FEditorScriptExecutionGuard ScriptGuard;
	if (!Session.Choose(*Asset.Get(), Token, Plan, Profile->Roll))
	{
		Report->SetText(FText::FromString(TEXT("Переход отклонён. Проверьте условия и последствия.\n")
			+ FString::Join(Session.TransitionTrace, TEXT("\n"))));
		return;
	}
	Path.Add(Token.Reply);
	Display();
}

void SFOLDDialoguePreview::Display()
{
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("Узел %s   ·   Шаг %d   ·   Бросок %d   ·   Выбрано ответов %d"),
		*Session.Current.ToString().Left(8), Session.Step, Profile->Roll, Plan.State.ChosenReplies.Num()));
	for (int32 I = Session.Returns.Num()-1; I >= 0; --I)
	{
		const auto ID = Session.Returns[I];
		const auto* Next = Asset->Nodes.Find(ID);
		Lines.Add(FString::Printf(TEXT("↩ %s   %s"),*ID.ToString().Left(8),
			Next ? *Next->Text.ToString().Left(54) : TEXT("?")));
	}
	Lines.Append(Diagnostics);
	Lines.Append(Session.TransitionTrace);
	Lines.Add(FString::Printf(TEXT("Опыт %d   ·   Память %s   ·   Факты %s"), Plan.State.Experience,
		*Plan.State.Memory.ToStringSimple(), *Plan.State.Facts.ToStringSimple()));
	if (Session.bFinished)
	{
		if (Session.Exit == EFOLDDialogueExit::Combat)
		{
			const auto& Node = Asset->Nodes.FindChecked(Session.Current);
			Lines.Add(Node.Roster ? TEXT("Состав боя   ") + Node.Roster->GetName()
				: FString(TEXT("Состав боя   собеседники")));
		}
		Diagnostics = MoveTemp(Lines);
		switch (Session.Exit)
		{
		case EFOLDDialogueExit::Leave: Stop(TEXT("Разговор завершён")); break;
		case EFOLDDialogueExit::Combat: Stop(TEXT("Начало боя")); break;
		case EFOLDDialogueExit::Trade: Stop(TEXT("Переход к торговле")); break;
		}
		return;
	}
	const auto View = Session.Describe(*Asset.Get(), Plan.State, true);
	if (!View.HasEnabledResponse()) Lines.Insert(View.Notice.ToString(), 0);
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
