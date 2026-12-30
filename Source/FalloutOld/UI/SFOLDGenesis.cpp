#include "UI/SFOLDGenesis.h"

#include "Character/FOLDAppearanceCatalog.h"
#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "UI/FOLDCharacterConsole.h"
#include "UI/FOLDSpecialRows.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/SOverlay.h"

using namespace FOLDRetro;

void SFOLDGenesis::Construct(const FArguments&, UFOLDCharacterScreen* Owner, UFOLDCharacterDefinition* Definition, bool bMenu)
{
	Screen = Owner;
	Type = Definition;
	bFromMenu = bMenu;
	Draft = Type->NewDraft();
	if (bMenu && !Type->Creation->Profiles.IsEmpty()) Pick(0);
	else Open(EView::Sheet);
}

void SFOLDGenesis::Track(TSharedRef<SWidget> Button, int32 Id)
{
	Controls.Add(Id, Button);
}

void SFOLDGenesis::Explain(TSharedRef<SButton> Button, int32 Id)
{
	const auto Event = FSimpleDelegate::CreateSP(this, &SFOLDGenesis::Describe, Id);
	Button->SetOnHovered(Event);
	Button->SetOnFocusReceived(Event);
	Track(Button, Id);
}

EActiveTimerReturnType SFOLDGenesis::FocusControl(double, float)
{
	bFocusQueued = false;
	if (const auto Target = Controls.FindRef(Desired).Pin())
		FSlateApplication::Get().SetKeyboardFocus(Target, EFocusCause::SetDirectly);
	return EActiveTimerReturnType::Stop;
}

void SFOLDGenesis::Draw(int32 Focus)
{
	Controls.Reset();
	Card.Reset();
	NameInput.Reset();
	if (View != EView::Appearance) Preview.Clear();
	FPanel Base(FVector2D(640,480));
	Base.Box(TEXT("Hull"),0,0,640,480,11,11);
	if (View == EView::Profiles) Profiles(Base);
	else Sheet(Base);

	const bool bOverlay = View != EView::Sheet && View != EView::Profiles;
	auto Surface = SNew(SOverlay);
	const auto Background = Base.Finish(Screen.Get());
	Surface->AddSlot()[Background];
	if (bOverlay)
	{
		Background->SetVisibility(EVisibility::HitTestInvisible);
		Controls.Reset();
		FPanel Layer(FVector2D(640,480));
		Layer.Fill(0,0,640,480,FLinearColor(0,0,0,.68f));
		if (View == EView::Appearance) Appearance(Layer);
		else if (View == EView::Options || View == EView::Reset) Options(Layer);
		else Identity(Layer);
		Surface->AddSlot()[Layer.Finish(Screen.Get())];
	}
	ChildSlot[Surface];
	Desired = Focus;
	if (Desired != INDEX_NONE && !bFocusQueued)
	{
		bFocusQueued = true;
		RegisterActiveTimer(0.f,FWidgetActiveTimerDelegate::CreateSP(this,&SFOLDGenesis::FocusControl));
	}
}

void SFOLDGenesis::Pick(int32 Index)
{
	const auto& ProfilesData = Type->Creation->Profiles;
	if (ProfilesData.IsEmpty()) return;
	Current = (Index + ProfilesData.Num()) % ProfilesData.Num();
	Draft = ProfilesData[Current].Draft;
	Open(EView::Profiles);
}

void SFOLDGenesis::Open(EView Next)
{
	Error.Reset();
	View = Next;
	Working = Draft.Personal;
	Draw(Next == EView::Sheet ? Highlight : 100);
}

bool SFOLDGenesis::Back()
{
	if (bSubmitted) return true;
	if (View == EView::Profiles) return false;
	if (View == EView::Sheet)
	{
		if (!bFromMenu || Type->Creation->Profiles.IsEmpty()) return false;
		Pick(Current);
		return true;
	}
	if (View == EView::Reset) Open(EView::Options);
	else
	{
		const auto Old = View;
		View = EView::Sheet;
		Error.Reset();
		Draw(Old == EView::Options ? 94 : 90 + int32(Old) - int32(EView::Name));
	}
	return true;
}

FReply SFOLDGenesis::OnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	const auto K = Key.GetKey();
	if (K == EKeys::Escape || K == EKeys::Gamepad_FaceButton_Right)
	{
		if (!Key.IsRepeat() && Screen.IsValid()) Screen->Back();
		return FReply::Handled();
	}
	if (View == EView::Name && K == EKeys::Enter)
	{
		if (!Key.IsRepeat()) Accept();
		return FReply::Handled();
	}
	if (View == EView::Profiles && (K == EKeys::Left || K == EKeys::Right))
	{
		Pick(Current + (K == EKeys::Left ? -1 : 1));
		return FReply::Handled();
	}
	return SCompoundWidget::OnPreviewKeyDown(Geometry,Key);
}

void SFOLDGenesis::Commit()
{
	auto* Owner = Screen.Get();
	if (!Owner || !Owner->IsActivated() || bSubmitted || !Type.IsValid()) return;
	FFOLDProgression Result;
	Error = Type->CheckDraft(Draft,Result);
	if (!Error.IsEmpty())
	{
		if (View == EView::Profiles) return Draw(100);
		const auto& Name = Draft.Personal.Identity.Name;
		if (Name.TrimStartAndEnd().IsEmpty() || Name.Len() > Type->Creation->NameLimit) return Draw(90);
		if (Draft.Attributes.Total() != Type->CreationBudget()) return Draw(0);
		return Draw(Draft.TaggedSkills.Num() != 3 ? 10 : 30);
	}
	bSubmitted = true;
	if (bFromMenu)
	{
		if (Owner->GetGameInstance()->GetSubsystem<UPersistentDataSubsystem>()->StartCampaign(Draft))
			return Owner->DeactivateWidget();
	}
	else if (auto* Player = Owner->Customer.Get(); Player && Player == Selected(*Owner)
		&& Player == UFOLDStatics::GetPlayerCharacter(Owner)
		&& !Player->GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat())
	{
		auto* Hero = Player->CharacterExtension->GetCharacterInstance();
		if (Hero && Hero->GetDefinition() == Type.Get() && Hero->FinalizeCreation(Draft))
			return Owner->DeactivateWidget();
	}
	bSubmitted = false;
	Error = TEXT("Не удалось начать игру. Проверьте доступность персонажа и карты.");
	Draw();
}

void SFOLDGenesis::Change(int32 Field, int32 Delta)
{
	Error.Reset();
	int32& Value = Draft.Attributes.*Attributes[Field].Value;
	if (!FMath::IsWithinInclusive(Value+Delta,1,10)) Error = TEXT("Характеристика должна быть от 1 до 10");
	else if (Draft.Attributes.Total()+Delta > Type->CreationBudget()) Error = TEXT("Нет свободных очков SPECIAL");
	else Value += Delta;
	Highlight = Field;
	Draw(50 + Field*2 + (Delta > 0));
}

void SFOLDGenesis::Toggle(FGameplayTag ChoiceTag, bool bTrait)
{
	auto Candidate = Draft;
	auto& Tags = bTrait ? Candidate.Personal.Traits : Candidate.TaggedSkills;
	if (Tags.HasTagExact(ChoiceTag)) Tags.RemoveTag(ChoiceTag);
	else Tags.AddTag(ChoiceTag);
	FFOLDProgression PreviewSheet;
	Error = Type->CheckDraft(Candidate, PreviewSheet, false);
	if (Error.IsEmpty()) Draft = MoveTemp(Candidate);
	Draw(Highlight);
}
