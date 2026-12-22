#include "PlayerController/FOLDPlayerController.h"

#include "EnhancedInputComponent.h"
#include "PlayerController/FOLDNavigationPreview.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "PlayerController/PlayerControllerConfig.h"
#include "Core/Misc/PlayerView.h"
#include "Engine/World.h"
#include "Core/Misc/FOLDStatics.h"

AFOLDPlayerController::AFOLDPlayerController()
{
	CreateDefaultSubobject<UFOLDNavigationPreview>(TEXT("NavigationPreview"));
	CreateDefaultSubobject<UFOLDSelectionComponent>(TEXT("Selection"));
	CreateDefaultSubobject<UFOLDInteractionPresenter>(TEXT("InteractionPresenter"));
}

void AFOLDPlayerController::Initialize(UPlayerControllerConfig* InConfig)
{
	if (IsValid(PlayerView) || !IsValid(InConfig) || !InConfig->InputHandlerClass || !InConfig->CursorContextClass) return;
	auto* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput) return;

	const AActor* PlayerActor = UFOLDStatics::GetPlayerCharacter(GetWorld());
	const FTransform InitialView = PlayerActor ? PlayerActor->GetActorTransform() : FTransform::Identity;
	PlayerView = GetWorld()->SpawnActor<APlayerView>(InitialView.GetLocation(), InitialView.Rotator());
	if (!PlayerView) return;
	bAutoManageActiveCameraTarget = false;
	SetViewTarget(PlayerView);

	FInputModeGameOnly Mode;
	Mode.SetConsumeCaptureMouseDown(false);
	SetInputMode(Mode);

	auto* Handler = NewObject<UFOLDInputComponent>(this, InConfig->InputHandlerClass);
	Handler->RegisterComponent();
	Handler->Initialize(EnhancedInput, InConfig->InputConfig);

	auto* Cursor = NewObject<UFOLDCursorComponent>(this, InConfig->CursorContextClass);
	Cursor->RegisterComponent();
	auto* CursorController = NewObject<UCursorController>(this,
		InConfig->CursorController ? InConfig->CursorController.Get() : UCursorController::StaticClass());
	CursorController->RegisterComponent();
	CursorController->Init(InConfig->CursorWidget, InConfig->CursorIcons);
}

void AFOLDPlayerController::BeginPlay()
{
	Super::BeginPlay();
	Initialize(PlayerControllerConfig);
}
