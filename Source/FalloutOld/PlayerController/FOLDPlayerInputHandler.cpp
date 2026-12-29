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
#include "PlayerController/FOLDPlayerView.h"

void UFOLDPlayerInputHandler::BindInputEvents()
{
	if (const auto* Toggle = Config->FindAction(FOLDTags::InputToggleCombat))
	{
		InputComponent->BindAction(Toggle, ETriggerEvent::Started, this, &UFOLDPlayerInputHandler::OnToggleCombat);
	}
	auto Bind = [this](FGameplayTag Tag, void (UFOLDPlayerInputHandler::*Handler)(const FInputActionValue&),
		ETriggerEvent Trigger = ETriggerEvent::Started)
	{
		if (const auto* Action = Config->FindAction(Tag))
		{
			InputComponent->BindAction(Action, Trigger, this, Handler);
		}
	};
	Bind(FOLDTags::InputCursorAction, &UFOLDPlayerInputHandler::OnCursorAction);
	Bind(FOLDTags::InputCursorContext, &UFOLDPlayerInputHandler::OnCursorContext);
	Bind(FOLDTags::InputCancel, &UFOLDPlayerInputHandler::OnCancel);
	Bind(FOLDTags::InputCameraMove, &UFOLDPlayerInputHandler::OnCameraMove, ETriggerEvent::Triggered);
	Bind(FOLDTags::InputCameraRotate, &UFOLDPlayerInputHandler::OnCameraRotate, ETriggerEvent::Triggered);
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

AFOLDPlayerView* UFOLDPlayerInputHandler::GetCamera() const
{
	const auto* PC = Cast<APlayerController>(GetOwner());
	return PC && !IsGameplayBlocked() ? Cast<AFOLDPlayerView>(PC->GetViewTarget()) : nullptr;
}

void UFOLDPlayerInputHandler::OnCameraMove(const FInputActionValue& InputValue)
{
	if (InputValue.GetValueType() != EInputActionValueType::Axis2D) return;
	if (auto* View = GetCamera()) View->Pan(InputValue.Get<FVector2D>(), GetWorld()->GetDeltaSeconds());
}

void UFOLDPlayerInputHandler::OnCameraRotate(const FInputActionValue& InputValue)
{
	if (InputValue.GetValueType() != EInputActionValueType::Axis1D) return;
	if (auto* View = GetCamera()) View->Turn(InputValue.Get<float>());
}
