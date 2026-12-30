#include "PlayerController/FOLDInputComponent.h"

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

void UFOLDInputComponent::Initialize(UEnhancedInputComponent* InInputComponent, UInputConfig* InConfig)
{
	auto* Subsystem = GetInputSubsystem(GetOwner());
	if (!IsValid(InInputComponent) || !IsValid(InConfig) || !InConfig->InputMappingContext || !Subsystem) return;
	if (InputComponent == InInputComponent && Config == InConfig && BoundSubsystem.Get() == Subsystem
		&& BoundMapping.Get() == InConfig->InputMappingContext.Get()) return;

	ReleaseBindings();
	InputComponent = InInputComponent;
	Config = InConfig;
	BoundSubsystem = Subsystem;
	BoundMapping = Config->InputMappingContext.Get();
	Subsystem->AddMappingContext(BoundMapping.Get(), 1);
	BindInputEvents();
}

void UFOLDInputComponent::AddLocalMapping(UInputMappingContext* Mapping)
{
	if (!Mapping || !BoundSubsystem.IsValid()) return;
	if (LocalMapping) BoundSubsystem->RemoveMappingContext(LocalMapping);
	LocalMapping = Mapping;
	BoundSubsystem->AddMappingContext(Mapping, 2);
}

void UFOLDInputComponent::ReleaseBindings()
{
	if (IsValid(InputComponent.Get())) InputComponent->ClearBindingsForObject(this);
	// The controller may already have lost its local player during teardown.
	if (BoundSubsystem.IsValid() && BoundMapping.IsValid())
	{
		BoundSubsystem->RemoveMappingContext(BoundMapping.Get());
	}
	if (BoundSubsystem.IsValid() && LocalMapping) BoundSubsystem->RemoveMappingContext(LocalMapping);
	LocalMapping = nullptr;
	BoundMapping.Reset();
	BoundSubsystem.Reset();
	InputComponent = nullptr;
	Config = nullptr;
}

void UFOLDInputComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseBindings();
	Super::EndPlay(EndPlayReason);
}
