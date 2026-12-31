#include "PlayerController/FOLDInteractionPresenter.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Actions/FOLDTargetAction.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Character/FOLDCharacterInstance.h"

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
	StopAiming();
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

void UFOLDInteractionPresenter::Aim(FFOLDActionRequest Order)
{
	auto* Selection = GetOwner()->FindComponentByClass<UFOLDSelectionComponent>();
	auto* Actor = Selection ? Cast<AFOLDCharacter>(Selection->GetSelected()) : nullptr;
	if (!Actor || !Actor->GetEntityInstance() || !UFOLDTargetSettings::Find(Order.ActionTag)) return;
	Pending = MoveTemp(Order);
	Pending.PerformerID = Actor->GetEntityInstance()->GetInstanceID();
	Pending.RequestID = FGuid::NewGuid();
	Pending.bPlayerOrder = true;
	EstimateView = {};
	EstimateView.Reason = TEXT("Выберите цель");
	OnTargetChanged.Broadcast();
}

void UFOLDInteractionPresenter::StopAiming()
{
	if (!IsAiming()) return;
	Pending = {};
	EstimateView = {};
	OnTargetChanged.Broadcast();
}

bool UFOLDInteractionPresenter::UpdateAim(const FFOLDInteractionQuery& Query, FString& Hint)
{
	auto* Actor = Cast<AFOLDCharacter>(Query.Interactor.Get());
	if (!Actor || !IsAiming()) return false;
	const auto* Old = Pending.Hit.GetActor();
	Pending.Hit = Query.Hit;
	auto View = Actor->Actions->Preview(Pending);
	Hint = View.Reason;
	const bool bChanged = Old != Query.Hit.GetActor() || EstimateView.Result != View.Result
		|| EstimateView.Reason != View.Reason || EstimateView.bApproach != View.bApproach
		|| EstimateView.ActionAP != View.ActionAP || EstimateView.MoveAP != View.MoveAP;
	EstimateView = MoveTemp(View);
	if (bChanged) OnTargetChanged.Broadcast();
	return EstimateView.Result == EFOLDActionResult::Success;
}

void UFOLDInteractionPresenter::PrimaryAction()
{
	if (!SnapshotFocus()) return;
	if (IsAiming())
	{
		if (EstimateView.Result != EFOLDActionResult::Success)
			return ShowNotice(FText::FromString(EstimateView.Reason));
		auto Request = Pending;
		StopAiming();
		if (auto* Actor = Cast<AFOLDCharacter>(Focus.Interactor.Get())) Actor->Hero->Submit(Request);
		return;
	}
	SendCommand(Options.IsEmpty() ? nullptr : &Options[0]);
}

void UFOLDInteractionPresenter::OpenMenu()
{
	if (IsAiming()) return StopAiming();
	auto* PC = Cast<APlayerController>(GetOwner());
	auto* Layout = UPrimaryGameLayout::GetPrimaryGameLayout(PC);
	if (!Layout || UFOLDPrimaryGameLayout::BlocksGameplay(PC) || !SnapshotFocus()) return;
	for (const auto& Skill : GetDefault<UFOLDTargetSettings>()->Skills)
	{
		if (Skill.Title.IsEmpty() || !Skill.Supports(Focus.Hit.GetActor())) continue;
		auto& Option = Options.AddDefaulted_GetRef();
		Option.Action = Skill.Action;
		Option.Label = FText::FromString(Skill.Title);
		Option.Priority = -10;
	}
	FOLDInteraction::SortAndDeduplicate(Options);
	if (Options.IsEmpty()) return;

	TArray<FText> Labels;
	TArray<FGameplayTag> Commands;
	for (const auto& Option : Options)
	{
		Labels.Add(Option.Label);
		Commands.Add(Option.Action);
	}
	// Capture the same viewport pointer used for the trace, before CommonUI changes focus.
	TOptional<FVector2D> ScreenPoint;
	float X, Y;
	if (PC->GetMousePosition(X, Y))
	{
		const auto& Geometry = UWidgetLayoutLibrary::GetViewportWidgetGeometry(this);
		ScreenPoint = Geometry.LocalToAbsolute(FVector2D(X,Y) / FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(this)));
	}
	Popup = Layout->PushWidgetToLayerStack<UFOLDInteractionPopup>(
		FOLDTags::LayerGameMenu, UFOLDInteractionPopup::StaticClass(),
		[this, &Labels, &Commands, ScreenPoint](UFOLDInteractionPopup& Menu)
		{
			Menu.Configure(MoveTemp(Labels), UFOLDInteractionPopup::FOnChoice::CreateUObject(this, &ThisClass::Select), MoveTemp(Commands), ScreenPoint);
		});
}

void UFOLDInteractionPresenter::Select(int32 Index)
{
	if (!Options.IsValidIndex(Index)) return;
	const auto Choice = Options[Index];
	if (UFOLDTargetSettings::Find(Choice.Action))
	{
		FFOLDActionRequest Order;
		Order.ActionTag = Choice.Action;
		Aim(Order);
		FString Hint;
		UpdateAim(Focus, Hint);
		if (auto* Actor = Cast<AFOLDCharacter>(Focus.Interactor.Get()))
		{
			auto Request = Pending;
			const auto View = EstimateView;
			StopAiming();
			if (View.Result != EFOLDActionResult::Success) return ShowNotice(FText::FromString(View.Reason));
			Actor->Hero->Submit(Request);
		}
		return;
	}
	SendCommand(&Choice);
}

void UFOLDInteractionPresenter::Cancel()
{
	if (IsAiming()) return StopAiming();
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
