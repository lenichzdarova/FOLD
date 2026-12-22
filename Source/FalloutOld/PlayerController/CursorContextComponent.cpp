#include "CursorContextComponent.h"

#include "Abilities/GameplayAbility_Interaction.h"
#include "Abilities/GameplayAbility_MoveToLocation.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "CursorController.h"
#include "FOLDGameplayTags.h"
#include "FOLDInteractionPopup.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FOLD_Statics.h"
#include "TimerManager.h"

UCursorContextComponent::UCursorContextComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.08f;
}

void UCursorContextComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (!bMenuOpen) Refresh();
	else if (!IsValid(Focus.Hit.GetActor()) || !IsValid(Focus.Interactor)) ClosePopup();
}

void UCursorContextComponent::Refresh()
{
	auto* PC = Cast<APlayerController>(GetOwner());
	Focus = {};
	Options.Reset();
	if (!PC) return;

	Focus.Interactor = UFOLD_Statics::GetPlayerCharacter(GetWorld());
	PC->GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), true, Focus.Hit);
	Options = FOLDInteraction::Gather(Focus);
	if (auto* Cursor = PC->FindComponentByClass<UCursorController>())
	{
		FGameplayTag Icon;
		if (!Options.IsEmpty()) Icon = Options[0].Cursor.IsValid() ? Options[0].Cursor : Options[0].Action;
		Cursor->SetCursorContextGameplayTag(Icon);
	}
}

void UCursorContextComponent::PrimaryAction()
{
	if (bMenuOpen)
	{
		ClosePopup();
		return;
	}
	ClosePopup();
	Refresh();
	SendCommand(Options.IsEmpty() ? nullptr : &Options[0]);
}

void UCursorContextComponent::OpenMenu()
{
	ClosePopup();
	Refresh();
	if (Options.IsEmpty()) return;
	TArray<FText> Labels;
	for (const auto& Option : Options) Labels.Add(Option.Label);
	ShowPopup(false, Labels);
}

void UCursorContextComponent::Select(int32 Index)
{
	if (!bMenuOpen || !Options.IsValidIndex(Index)) return;
	const auto Choice = Options[Index];
	ClosePopup();
	SendCommand(&Choice);
}

void UCursorContextComponent::CancelMovement()
{
	auto* Player = UFOLD_Statics::GetPlayerCharacter(GetWorld());
	auto* ASC = Player ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player, true) : nullptr;
	if (!ASC) return;
	for (UClass* Type : {UGameplayAbility_Interaction::StaticClass(), UGameplayAbility_MoveToLocation::StaticClass()})
	{
		if (auto* Spec = ASC->FindAbilitySpecFromClass(Type); Spec && Spec->IsActive())
		{
			ASC->CancelAbilityHandle(Spec->Handle);
		}
	}
}

void UCursorContextComponent::Cancel()
{
	ClosePopup();
	CancelMovement();
}

void UCursorContextComponent::SendCommand(const FFOLDInteractionOption* Choice)
{
	AActor* Player = Focus.Interactor.Get();
	AActor* Target = Focus.Hit.GetActor();
	if (!IsValid(Player) || Player != UFOLD_Statics::GetPlayerCharacter(GetWorld())
		|| !Focus.Hit.bBlockingHit || !IsValid(Target) || Player == Target) return;
	auto* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player, true);
	if (!ASC) return;

	FGameplayEventData Event;
	Event.Instigator = Player;
	Event.Target = Target;
	Event.EventTag = FOLDTags::MoveToLocation;
	Event.TargetData.Add(new FGameplayAbilityTargetData_SingleTargetHit(Focus.Hit));
	if (Choice)
	{
		auto* Request = NewObject<UFOLDInteractionRequest>(this);
		if (!FOLDInteraction::Resolve(Focus, *Choice, Request->Selection)) return;
		Event.OptionalObject = Request;
		Event.EventTag = FOLDTags::Interact;
	}
	CancelMovement();
	ASC->HandleGameplayEvent(Event.EventTag, &Event);
}

void UCursorContextComponent::ShowNotice(const FText& Message)
{
	ClosePopup();
	ShowPopup(true, {Message});
	GetWorld()->GetTimerManager().SetTimer(NoticeTimer, this, &UCursorContextComponent::ClosePopup, 2.5f, false);
}

void UCursorContextComponent::ShowPopup(bool bNotice, const TArray<FText>& Labels)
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
		Popup->OnChoice.BindUObject(this, &UCursorContextComponent::Select);
		PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
	}
}

void UCursorContextComponent::ClosePopup()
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

void UCursorContextComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	ClosePopup();
	Super::EndPlay(Reason);
}
