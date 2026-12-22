#include "PlayerDefaultInputHandler.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Abilities/GameplayAbility_Interaction.h"
#include "Abilities/GameplayAbility_MoveToLocation.h"
#include "FOLDGameplayTags.h"
#include "CursorContextComponent.h"
#include "EnhancedInputComponent.h"
#include "FOLD_ActorRefSubsystem.h"
#include "Interaction/InteractableActorComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FOLD_Statics.h"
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
	if (RequestContext) InputComponent->BindAction(RequestContext, ETriggerEvent::Triggered, this, &UPlayerDefaultInputHandler::OnCursorContext);
	if (Cancel) InputComponent->BindAction(Cancel, ETriggerEvent::Started, this, &UPlayerDefaultInputHandler::OnCancel);
	if (CameraMove) InputComponent->BindAction(CameraMove,ETriggerEvent::Triggered, this, &UPlayerDefaultInputHandler::OnCameraMove);
	if (CameraRotate) InputComponent->BindAction(CameraRotate, ETriggerEvent::Triggered, this, &UPlayerDefaultInputHandler::OnCameraRotate);
}

namespace
{
	void CancelCursorActions(UAbilitySystemComponent& ASC)
	{
		for (UClass* Type : {UGameplayAbility_Interaction::StaticClass(), UGameplayAbility_MoveToLocation::StaticClass()})
		{
			if (auto* Spec = ASC.FindAbilitySpecFromClass(Type); Spec && Spec->IsActive())
			{
				ASC.CancelAbilityHandle(Spec->Handle);
			}
		}
	}
}

void UPlayerDefaultInputHandler::OnCursorAction(const FInputActionValue& InputValue)
{
	const FHitResult HitResult = GetHitResult();
	AActor* Target = HitResult.GetActor();
	AActor* Controlled = GetControlledActor();
	auto* Interface = Cast<IAbilitySystemInterface>(Controlled);
	auto* ASC = Interface ? Interface->GetAbilitySystemComponent() : nullptr;
	if (!ASC || !HitResult.bBlockingHit || !IsValid(Target)) return;

	const FGameplayTag Tag = Target->FindComponentByClass<UInteractableActorComponent>()
		? FOLDTags::Interact.GetTag() : FOLDTags::MoveToLocation.GetTag();
	FGameplayEventData Event;
	Event.Instigator = Controlled;
	Event.Target = Target;
	Event.EventTag = Tag;
	Event.TargetData.Add(new FGameplayAbilityTargetData_SingleTargetHit(HitResult));
	CancelCursorActions(*ASC);
	ASC->HandleGameplayEvent(Tag, &Event);
}

void UPlayerDefaultInputHandler::OnCursorContext(const FInputActionValue& InputValue)
{
}

void UPlayerDefaultInputHandler::OnCancel(const FInputActionValue& InputValue)
{
	if (auto* Interface = Cast<IAbilitySystemInterface>(GetControlledActor()))
	{
		if (auto* ASC = Interface->GetAbilitySystemComponent()) CancelCursorActions(*ASC);
	}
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

FHitResult UPlayerDefaultInputHandler::GetHitResult() const
{
	auto* Controller = Cast<APlayerController>(GetOuter());
	auto* Cursor = Controller ? Controller->FindComponentByClass<UCursorContextComponent>() : nullptr;
	return Cursor ? Cursor->GetHitResult() : FHitResult();
}

AActor* UPlayerDefaultInputHandler::GetControlledActor() const
{
	return UFOLD_Statics::GetPlayerCharacter(GetWorld());
}
