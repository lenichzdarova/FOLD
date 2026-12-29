#include "PlayerController/FOLDInteractionPresenter.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"

#include "Actions/FOLDActionComponent.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "Character/FOLDHeroComponent.h"
#include "PlayerController/FOLDCursorComponent.h"
#include "Core/FOLDGameplayTags.h"
#include "UI/FOLDInteractionPopup.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "GameFramework/PlayerController.h"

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
	ClosePopup();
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
	if (!SnapshotFocus()) return;
	SendCommand(Options.IsEmpty() ? nullptr : &Options[0]);
}

void UFOLDInteractionPresenter::OpenMenu()
{
	auto* PC = Cast<APlayerController>(GetOwner());
	auto* Layout = UPrimaryGameLayout::GetPrimaryGameLayout(PC);
	if (!Layout || UFOLDPrimaryGameLayout::BlocksGameplay(PC) || !SnapshotFocus() || Options.IsEmpty()) return;

	TArray<FText> Labels;
	TArray<FGameplayTag> Commands;
	for (const auto& Option : Options)
	{
		Labels.Add(Option.Label);
		Commands.Add(Option.Action);
	}
	Popup = Layout->PushWidgetToLayerStack<UFOLDInteractionPopup>(
		FOLDTags::LayerGameMenu, UFOLDInteractionPopup::StaticClass(),
		[this, &Labels, &Commands](UFOLDInteractionPopup& Menu)
		{
			Menu.Configure(MoveTemp(Labels), UFOLDInteractionPopup::FOnChoice::CreateUObject(this, &ThisClass::Select), MoveTemp(Commands));
		});
}

void UFOLDInteractionPresenter::Select(int32 Index)
{
	if (!Options.IsValidIndex(Index)) return;
	const auto Choice = Options[Index];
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
	const auto* Encounter = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	if (!Choice && Encounter && Encounter->IsHostile(Hero->GetOwner(), Focus.Hit.GetActor()))
		Request.ActionTag = FOLDTags::Attack;
	if (Choice) Request.Choice = *Choice;
	const auto* PC = Cast<APlayerController>(GetOwner());
	const bool bQueue = PC && (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift));
	if (!Hero->Submit(Request, bQueue).IsValid())
	{
		ShowNotice(NSLOCTEXT("FOLD", "CommandRejected", "Не удалось поставить команду в очередь."));
	}
}

void UFOLDInteractionPresenter::ShowNotice(const FText& Message)
{
	OnNotice.Broadcast(Message);
}

void UFOLDInteractionPresenter::ClosePopup()
{
	if (Popup.IsValid() && Popup->IsActivated()) Popup->DeactivateWidget();
	Popup.Reset();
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
