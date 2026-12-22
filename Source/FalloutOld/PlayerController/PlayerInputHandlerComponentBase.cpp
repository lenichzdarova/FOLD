#include "PlayerInputHandlerComponentBase.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"

namespace
{
	UEnhancedInputLocalPlayerSubsystem* GetInputSubsystem(AActor* Owner)
	{
		const auto* Controller = Cast<APlayerController>(Owner);
		return Controller ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer()) : nullptr;
	}
}

void UPlayerInputHandlerComponentBase::Initialize(UEnhancedInputComponent* InInputComponent, TSoftObjectPtr<UInputConfig> InConfig)
{
	InputComponent = InInputComponent;
	Config = InConfig.LoadSynchronous();
	auto* Subsystem = GetInputSubsystem(GetOwner());
	if (!InputComponent || !Config || !Config->InputMappingContext || !Subsystem) return;
	Subsystem->AddMappingContext(Config->InputMappingContext.Get(), 1);
	BindInputEvents();
}

UInputAction* UPlayerInputHandlerComponentBase::GetInputActionFromConfig(FGameplayTag KeyTag)
{
	return Config ? Config->InputActions.FindRef(KeyTag).Get() : nullptr;
}

void UPlayerInputHandlerComponentBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(InputComponent)) InputComponent->ClearBindingsForObject(this);
	if (auto* Subsystem = GetInputSubsystem(GetOwner()); Subsystem && Config && Config->InputMappingContext)
	{
		Subsystem->RemoveMappingContext(Config->InputMappingContext.Get());
	}
	Super::EndPlay(EndPlayReason);
}
