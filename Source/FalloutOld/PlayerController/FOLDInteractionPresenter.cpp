#include "PlayerController/FOLDInteractionPresenter.h"
#include "Engine/World.h"

#include "Actions/FOLDActionComponent.h"
#include "Combat/FOLDEncounter.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Character/FOLDHeroComponent.h"
#include "PlayerController/FOLDCursorComponent.h"
#include "Core/FOLDGameplayTags.h"
#include "UI/FOLDInteractionPopup.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

void UFOLDInteractionPresenter::BeginPlay()
{
	Super::BeginPlay();
	const auto* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalController()) return;
	if (auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>())
	{
		Modes->OnModeChanged.AddUniqueDynamic(this, &UFOLDInteractionPresenter::HandleModeChanged);
	}
}

void UFOLDInteractionPresenter::HandleModeChanged(EFOLDPlayMode PreviousMode, EFOLDPlayMode NewMode)
{
	Focus = {};
	Options.Reset();
	ShowNotice(NewMode == EFOLDPlayMode::Combat
		? NSLOCTEXT("FOLD", "CombatMode", "Бой")
		: NSLOCTEXT("FOLD", "ExplorationMode", "Исследование"));
}

bool UFOLDInteractionPresenter::SnapshotFocus()
{
	auto* Cursor = GetOwner()->FindComponentByClass<UFOLDCursorComponent>();
	if (!Cursor) return false;
	Cursor->Refresh();
	Focus = Cursor->GetFocus();
	Options = Cursor->GetFocusedOptions();
	return IsValid(Focus.Interactor) && IsValid(Focus.Hit.GetActor()) && Focus.Hit.bBlockingHit;
}

void UFOLDInteractionPresenter::PrimaryAction()
{
	if (bMenuOpen)
	{
		ClosePopup();
		return;
	}
	ClosePopup();
	if (!SnapshotFocus()) return;
	SendCommand(Options.IsEmpty() ? nullptr : &Options[0]);
}

void UFOLDInteractionPresenter::OpenMenu()
{
	ClosePopup();
	if (!SnapshotFocus()) return;
	if (Options.IsEmpty()) return;
	TArray<FText> Labels;
	for (const auto& Option : Options) Labels.Add(Option.Label);
	ShowPopup(false, Labels);
}

void UFOLDInteractionPresenter::Select(int32 Index)
{
	if (!bMenuOpen || !Options.IsValidIndex(Index)) return;
	const auto Choice = Options[Index];
	ClosePopup();
	SendCommand(&Choice);
}

void UFOLDInteractionPresenter::Cancel()
{
	ClosePopup();
	auto* Selection = GetOwner()->FindComponentByClass<UFOLDSelectionComponent>();
	if (auto* Hero = Selection ? Selection->ResolveHero() : nullptr) Hero->Cancel();
}

void UFOLDInteractionPresenter::SendCommand(const FFOLDInteractionOption* Choice)
{
	auto* Selection = GetOwner()->FindComponentByClass<UFOLDSelectionComponent>();
	auto* Hero = Selection ? Selection->ResolveHero() : nullptr;
	if (!Hero || Hero->GetOwner() != Focus.Interactor.Get() || !IsValid(Focus.Hit.GetActor())
		|| Focus.Hit.GetActor() == Hero->GetOwner()) return;
	FFOLDActionRequest Request;
	Request.Hit = Focus.Hit;
	Request.ActionTag = Choice ? Choice->Action : FOLDTags::MoveToLocation.GetTag();
	const auto* Encounter = GetWorld()->GetSubsystem<UFOLDEncounter>();
	if (!Choice && Encounter && Encounter->IsHostile(Hero->GetOwner(), Focus.Hit.GetActor()))
		Request.ActionTag = FOLDTags::Attack;
	if (Choice) Request.Choice = *Choice;
	Hero->Submit(Request);
}

void UFOLDInteractionPresenter::ShowNotice(const FText& Message)
{
	ClosePopup();
	ShowPopup(true, {Message});
	GetWorld()->GetTimerManager().SetTimer(NoticeTimer, this, &UFOLDInteractionPresenter::ClosePopup, 2.5f, false);
}

void UFOLDInteractionPresenter::ShowPopup(bool bNotice, const TArray<FText>& Labels)
{
	auto* PC = Cast<APlayerController>(GetOwner());
	if (!PC) return;
	Popup = CreateWidget<UFOLDInteractionPopup>(PC, UFOLDInteractionPopup::StaticClass());
	if (!Popup) return;
	Popup->Rows = Labels;
	Popup->bNotice = bNotice;
	if (!Popup->AddToPlayerScreen(100))
	{
		Popup = nullptr;
		return;
	}
	Popup->ForceLayoutPrepass();
	const FVector2D Size = Popup->GetDesiredSize();
	const float Scale = FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this));
	const FVector2D View = UWidgetLayoutLibrary::GetViewportSize(this) / Scale;
	FVector2D Position = UWidgetLayoutLibrary::GetMousePositionOnViewport(this) + FVector2D(8, 8);
	Position.X = FMath::Clamp(Position.X, 0., FMath::Max(0., View.X - Size.X));
	Position.Y = FMath::Clamp(Position.Y, 0., FMath::Max(0., View.Y - Size.Y));
	Popup->SetDesiredSizeInViewport(Size);
	Popup->SetPositionInViewport(Position, false);
	bMenuOpen = !bNotice;
	if (bNotice)
	{
		Popup->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		Popup->OnChoice.BindUObject(this, &UFOLDInteractionPresenter::Select);
		PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
	}
}

void UFOLDInteractionPresenter::ClosePopup()
{
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(NoticeTimer);
	if (Popup) Popup->RemoveFromParent();
	Popup = nullptr;
	if (bMenuOpen)
	{
		bMenuOpen = false;
		if (auto* PC = Cast<APlayerController>(GetOwner()))
		{
			PC->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
		}
	}
}

void UFOLDInteractionPresenter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto* Modes = GetWorld() ? GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr)
	{
		Modes->OnModeChanged.RemoveDynamic(this, &UFOLDInteractionPresenter::HandleModeChanged);
	}
	ClosePopup();
	Super::EndPlay(Reason);
}
