#include "PlayerController/FOLDInteractionPresenter.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Actions/FOLDTargetAction.h"
#include "Actions/FOLDTreatment.h"
#include "UI/FOLDTreatmentScreen.h"
#include "UI/FOLDCharacterConsole.h"
#include "Core/Misc/FOLDStatics.h"
#include "UI/FOLDRetroCharacter.h"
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

static TOptional<FVector2D> MenuAnchor(APlayerController* PC)
{
	TOptional<FVector2D> ScreenPoint;
	float X, Y;
	if (PC->GetMousePosition(X, Y))
	{
		const auto& Geometry = UWidgetLayoutLibrary::GetViewportWidgetGeometry(PC);
		ScreenPoint = Geometry.LocalToAbsolute(FVector2D(X,Y) / FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(PC)));
	}
	return ScreenPoint;
}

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
	if (auto* Person = Cast<AFOLDCharacter>(Query.Hit.GetActor()))
	{
		const auto Parts = FOLDTreatment::Injuries(*Person);
		if (!Parts.IsEmpty()) Pending.Zone = Parts[0];
	}
	auto View = Actor->Actions->Preview(Pending);
	Hint = View.Reason;
	const bool bChanged = Old != Query.Hit.GetActor() || EstimateView.Result != View.Result
		|| EstimateView.Reason != View.Reason || EstimateView.bApproach != View.bApproach
		|| EstimateView.ActionAP != View.ActionAP || EstimateView.MoveAP != View.MoveAP;
	EstimateView = MoveTemp(View);
	if (bChanged) OnTargetChanged.Broadcast();
	return EstimateView.Result == EFOLDActionResult::Success;
}

bool UFOLDInteractionPresenter::ChooseRecipient(FGuid ID)
{
	if (Pending.ActionTag != FOLDTags::Give) return false;
	auto* Recipient = UFOLDStatics::PartyActor(this, ID);
	if (!Recipient || Recipient->Health->bDead || ID == Pending.PerformerID)
	{
		ShowNotice(FText::FromString(TEXT("Выберите другого живого участника отряда")));
		return true;
	}
	auto Order = Pending;
	Order.TargetID = ID;
	Order.Hit = FHitResult(Recipient, nullptr, Recipient->GetActorLocation(), FVector::UpVector);
	Order.Hit.bBlockingHit = true;
	StopAiming();
	UFOLDCharacterScreen::OpenTransfer(Cast<APlayerController>(GetOwner()), Order);
	return true;
}

void UFOLDInteractionPresenter::PrimaryAction()
{
	if (!SnapshotFocus()) return;
	if (IsAiming())
	{
		if (Pending.ActionTag == FOLDTags::Give)
		{
			auto* Recipient = Cast<AFOLDCharacter>(Focus.Hit.GetActor());
			ChooseRecipient(Recipient && Recipient->GetEntityInstance() ? Recipient->GetEntityInstance()->GetInstanceID() : FGuid());
			return;
		}
		if (EstimateView.Result != EFOLDActionResult::Success)
			return ShowNotice(FText::FromString(EstimateView.Reason));
		auto Request = Pending;
		StopAiming();
		if (UFOLDTargetSettings::Find(Request.ActionTag)->IsMedical())
			return UFOLDTreatmentScreen::Open(Cast<APlayerController>(GetOwner()), Request);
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
	if (auto* Actor = Cast<AFOLDCharacter>(Focus.Interactor.Get()))
	{
		auto* User = Actor->CharacterExtension->GetCharacterInstance();
		if (User && GetDefault<UFOLDTargetSettings>()->UseOn.Supports(Focus.Hit.GetActor()))
		{
			for (const auto& Item : User->Inventory->Items())
			{
				FFOLDActionRequest Order;
				Order.ActionTag = FOLDTags::UseOn;
				Order.ItemID = Item->GetInstanceID();
				Order.OwnerID = User->GetInstanceID();
				Order.Hit = Focus.Hit;
				if (Actor->Actions->Evaluate(Order) != EFOLDActionResult::Success) continue;
				auto& Option = Options.AddDefaulted_GetRef();
				Option.Action = FOLDTags::UseOn;
				Option.Label = FText::FromString(TEXT("Предмет…"));
				Option.Priority = -20;
				break;
			}
		}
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
	const auto ScreenPoint = MenuAnchor(PC);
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
	if (Choice.Action == FOLDTags::UseOn)
	{
		auto* PC = Cast<APlayerController>(GetOwner());
		auto* Layout = UPrimaryGameLayout::GetPrimaryGameLayout(PC);
		auto* Actor = Cast<AFOLDCharacter>(Focus.Interactor.Get());
		if (!Layout || !Actor || !Actor->GetEntityInstance()) return;
		auto* User = Actor->CharacterExtension->GetCharacterInstance();
		TArray<FText> Labels;
		TArray<FFOLDActionRequest> Orders;
		for (const auto& Item : User->Inventory->Items())
		{
			FFOLDActionRequest Order;
			Order.RequestID = FGuid::NewGuid();
			Order.ActionTag = FOLDTags::UseOn;
			Order.ItemID = Item->GetInstanceID();
			Order.PerformerID = Order.OwnerID = User->GetInstanceID();
			Order.Hit = Focus.Hit;
			const auto View = Actor->Actions->Preview(Order);
			if (View.Result != EFOLDActionResult::Success) continue;
			Orders.Add(Order);
			Labels.Add(FText::FromString(FString::Printf(TEXT("%s × %d  ·  %d ОД"),
				*FOLDRetro::ItemName(Item), Item->GetQuantity(), View.ActionAP + View.MoveAP)));
		}
		if (Orders.IsEmpty()) return;
		Popup = Layout->PushWidgetToLayerStack<UFOLDInteractionPopup>(
			FOLDTags::LayerGameMenu, UFOLDInteractionPopup::StaticClass(),
			[&Labels, &Orders, Actor, Anchor=MenuAnchor(PC)](UFOLDInteractionPopup& Menu)
			{
				TArray<FGameplayTag> Types;
				Types.Init(FOLDTags::UseOn, Labels.Num());
				Menu.Configure(MoveTemp(Labels), UFOLDInteractionPopup::FOnChoice::CreateWeakLambda(Actor,
					[Actor, List = MoveTemp(Orders)](int32 Row)
					{
						if (List.IsValidIndex(Row)) Actor->Hero->Submit(List[Row]);
					}), MoveTemp(Types), Anchor);
			});
		return;
	}
	if (Choice.Action != FOLDTags::PickUp && UFOLDTargetSettings::Find(Choice.Action))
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
			if (UFOLDTargetSettings::Find(Request.ActionTag)->IsMedical())
				return UFOLDTreatmentScreen::Open(Cast<APlayerController>(GetOwner()), Request);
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
	if (Request.ActionTag == FOLDTags::PickUp)
	{
		auto* Ground = Cast<AFOLDItemActor>(Request.Hit.GetActor());
		if (Ground && Ground->GetItem() && Ground->GetItem()->GetQuantity()>1)
			return UFOLDCharacterScreen::PickUp(Cast<APlayerController>(GetOwner()),Cast<AFOLDCharacter>(Hero->GetOwner()),Request);
	}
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
