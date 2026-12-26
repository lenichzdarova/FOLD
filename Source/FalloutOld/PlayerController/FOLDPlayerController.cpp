#include "PlayerController/FOLDPlayerController.h"

#include "EnhancedInputComponent.h"
#include "UI/FOLDPresentation.h"
#include "Core/FOLDLog.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "PlayerController/FOLDNavigationPreview.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "PlayerController/PlayerControllerConfig.h"
#include "Core/Misc/PlayerView.h"
#include "Engine/World.h"
#include "Core/Misc/FOLDStatics.h"

AFOLDPlayerController::AFOLDPlayerController()
{
	CreateDefaultSubobject<UFOLDPresentation>(TEXT("Presentation"));
	CreateDefaultSubobject<UFOLDNavigationPreview>(TEXT("NavigationPreview"));
	CreateDefaultSubobject<UFOLDSelectionComponent>(TEXT("Selection"));
	CreateDefaultSubobject<UFOLDInteractionPresenter>(TEXT("InteractionPresenter"));
}

void AFOLDPlayerController::Initialize(UPlayerControllerConfig* InConfig)
{
	if (!IsLocalController() || IsValid(PlayerView)) return;
	if (const auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld()))
	{
		const auto* Experience = Manager->GetExperience();
		if (!Experience || !Experience->bEnablePlayerControls) return;
		if (Experience->ControllerConfig) InConfig = Experience->ControllerConfig.Get();
	}
	if (!IsValid(InConfig) || !InConfig->IsUsable())
	{
		UE_LOG(LogFOLDWorld, Error, TEXT("Cannot initialize player controls with %s"), *GetNameSafe(InConfig));
		return;
	}
	auto* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput) return;

	const AActor* PlayerActor = UFOLDStatics::GetPlayerCharacter(GetWorld());
	const FTransform InitialView = PlayerActor ? PlayerActor->GetActorTransform() : FTransform::Identity;
	PlayerView = GetWorld()->SpawnActor<APlayerView>(InitialView.GetLocation(), InitialView.Rotator());
	if (!PlayerView) return;
	bAutoManageActiveCameraTarget = false;
	SetViewTarget(PlayerView);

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
