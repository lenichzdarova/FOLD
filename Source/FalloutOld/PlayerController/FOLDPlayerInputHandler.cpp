#include "PlayerController/FOLDPlayerInputHandler.h"
#include "Core/FOLDGameplayTags.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "GameplayActors/FOLDCharacter.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/World.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "EnhancedInputComponent.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "GameFramework/PlayerController.h"
#include "Core/Misc/PlayerView.h"

void UFOLDPlayerInputHandler::BindInputEvents()
{
	Super::BindInputEvents();

	Action = GetInputActionFromConfig(FOLDTags::InputCursorAction);
	RequestContext = GetInputActionFromConfig(FOLDTags::InputCursorContext);
	Cancel = GetInputActionFromConfig(FOLDTags::InputCancel);
	CameraMove = GetInputActionFromConfig(FOLDTags::InputCameraMove);
	CameraRotate = GetInputActionFromConfig(FOLDTags::InputCameraRotate);

	if (const auto* ToggleCombat = Config->FindToggleCombatAction())
	{
		InputComponent->BindAction(ToggleCombat, ETriggerEvent::Started, this, &UFOLDPlayerInputHandler::OnToggleCombat);
	}
	if (Action) InputComponent->BindAction(Action, ETriggerEvent::Started, this, &UFOLDPlayerInputHandler::OnCursorAction);
	if (RequestContext) InputComponent->BindAction(RequestContext, ETriggerEvent::Started, this, &UFOLDPlayerInputHandler::OnCursorContext);
	if (Cancel) InputComponent->BindAction(Cancel, ETriggerEvent::Started, this, &UFOLDPlayerInputHandler::OnCancel);
	if (CameraMove) InputComponent->BindAction(CameraMove,ETriggerEvent::Triggered, this, &UFOLDPlayerInputHandler::OnCameraMove);
	if (CameraRotate) InputComponent->BindAction(CameraRotate, ETriggerEvent::Triggered, this, &UFOLDPlayerInputHandler::OnCameraRotate);
}

bool UFOLDPlayerInputHandler::IsGameplayBlocked() const
{
	return UFOLDPrimaryGameLayout::BlocksGameplay(Cast<APlayerController>(GetOwner()));
}

void UFOLDPlayerInputHandler::OnToggleCombat()
{
	if (IsGameplayBlocked()) return;
	auto* Encounter = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	if (Encounter && Encounter->GetActive())
	{
		const auto* Selection = GetOwner()->FindComponentByClass<UFOLDSelectionComponent>();
		if (Selection && Selection->GetSelected() == Encounter->GetActive()) Encounter->EndTurn(Encounter->GetActive());
		return;
	}
	auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	if (Modes && !Modes->ToggleCombatMode() && !Modes->IsChangingMode() && !Modes->IsInCombat())
	{
		if (auto* Presenter = GetOwner()->FindComponentByClass<UFOLDInteractionPresenter>())
			Presenter->ShowNotice(NSLOCTEXT("FOLD", "CombatNoPlacement", "Нет свободного места для начала боя."));
	}
}

void UFOLDPlayerInputHandler::OnCursorAction(const FInputActionValue& InputValue)
{
	if (IsGameplayBlocked()) return;
	if (auto* Cursor = GetOwner()->FindComponentByClass<UFOLDInteractionPresenter>()) Cursor->PrimaryAction();
}

void UFOLDPlayerInputHandler::OnCursorContext(const FInputActionValue& InputValue)
{
	if (IsGameplayBlocked()) return;
	if (auto* Cursor = GetOwner()->FindComponentByClass<UFOLDInteractionPresenter>()) Cursor->OpenMenu();
}

void UFOLDPlayerInputHandler::OnCancel(const FInputActionValue& InputValue)
{
	if (IsGameplayBlocked()) return;
	if (auto* Cursor = GetOwner()->FindComponentByClass<UFOLDInteractionPresenter>()) Cursor->Cancel();
}

void UFOLDPlayerInputHandler::OnCameraMove(const FInputActionValue& InputValue)
{
	if (IsGameplayBlocked()) return;
	if (InputValue.GetValueType() == EInputActionValueType::Axis2D)
	{
		FVector2D Value = InputValue.Get<FVector2D>();
		auto* PC = Cast<APlayerController>(GetOwner());
		AActor* ViewTarget = PC ? PC->GetViewTarget() : nullptr;
		if (APlayerView* PlayerView = Cast<APlayerView>(ViewTarget))
		{
			PlayerView->Move(Value);
		}
	}
}

void UFOLDPlayerInputHandler::OnCameraRotate(const FInputActionValue& InputValue)
{
	if (IsGameplayBlocked()) return;
	if (InputValue.GetValueType() == EInputActionValueType::Axis1D)
	{
		float Value = InputValue.Get<float>();
		auto* PC = Cast<APlayerController>(GetOwner());
		AActor* ViewTarget = PC ? PC->GetViewTarget() : nullptr;
		if (APlayerView* PlayerView = Cast<APlayerView>(ViewTarget))
		{
			PlayerView->SetRotation(Value);
		}
	}
}
