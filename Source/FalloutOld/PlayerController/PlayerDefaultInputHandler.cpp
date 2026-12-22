#include "PlayerDefaultInputHandler.h"
#include "CursorContextComponent.h"
#include "EnhancedInputComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PlayerView.h"


void UPlayerDefaultInputHandler::BindInputEvents()
{
	Super::BindInputEvents();

	Action = GetInputActionFromConfig(FGameplayTag::RequestGameplayTag("Input.CursorAction"));
	RequestContext = GetInputActionFromConfig(FGameplayTag::RequestGameplayTag("Input.CursorContext"));
	Cancel = GetInputActionFromConfig(FGameplayTag::RequestGameplayTag("Input.Cancel"));
	CameraMove = GetInputActionFromConfig(FGameplayTag::RequestGameplayTag("Input.CameraMove"));
	CameraRotate = GetInputActionFromConfig(FGameplayTag::RequestGameplayTag("Input.CameraRotate"));

	if (Action) InputComponent->BindAction(Action, ETriggerEvent::Started, this, &UPlayerDefaultInputHandler::OnCursorAction);
	if (RequestContext) InputComponent->BindAction(RequestContext, ETriggerEvent::Started, this, &UPlayerDefaultInputHandler::OnCursorContext);
	if (Cancel) InputComponent->BindAction(Cancel, ETriggerEvent::Started, this, &UPlayerDefaultInputHandler::OnCancel);
	if (CameraMove) InputComponent->BindAction(CameraMove,ETriggerEvent::Triggered, this, &UPlayerDefaultInputHandler::OnCameraMove);
	if (CameraRotate) InputComponent->BindAction(CameraRotate, ETriggerEvent::Triggered, this, &UPlayerDefaultInputHandler::OnCameraRotate);
}

void UPlayerDefaultInputHandler::OnCursorAction(const FInputActionValue& InputValue)
{
	if (auto* Cursor = GetOwner()->FindComponentByClass<UCursorContextComponent>()) Cursor->PrimaryAction();
}

void UPlayerDefaultInputHandler::OnCursorContext(const FInputActionValue& InputValue)
{
	if (auto* Cursor = GetOwner()->FindComponentByClass<UCursorContextComponent>()) Cursor->OpenMenu();
}

void UPlayerDefaultInputHandler::OnCancel(const FInputActionValue& InputValue)
{
	if (auto* Cursor = GetOwner()->FindComponentByClass<UCursorContextComponent>()) Cursor->Cancel();
}

void UPlayerDefaultInputHandler::OnCameraMove(const FInputActionValue& InputValue)
{	
	if (InputValue.GetValueType() == EInputActionValueType::Axis2D)
	{
		FVector2D Value = InputValue.Get<FVector2D>();
		APlayerCameraManager* CameraManager = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0);
		AActor* ViewTarget = CameraManager->GetViewTarget();
		if (APlayerView* PlayerView = Cast<APlayerView>(ViewTarget))
		{
			PlayerView->Move(Value);
		}
	}
}

void UPlayerDefaultInputHandler::OnCameraRotate(const FInputActionValue& InputValue)
{
	if (InputValue.GetValueType() == EInputActionValueType::Axis1D)
	{
		float Value = InputValue.Get<float>();
		APlayerCameraManager* CameraManager = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0);
		AActor* ViewTarget = CameraManager->GetViewTarget();
		if (APlayerView* PlayerView = Cast<APlayerView>(ViewTarget))
		{
			PlayerView->SetRotation(Value);
		}
	}
}
