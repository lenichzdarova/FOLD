#include "PlayerController/FOLDPlayerController.h"
#include "GameplayActors/FOLDCharacter.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "UI/FOLDCharacterConsole.h"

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

bool AFOLDPlayerController::IsInteractionBlocked()
{
	return UFOLDPrimaryGameLayout::BlocksGameplay(this);
}

bool AFOLDPlayerController::RequestExchange(AFOLDCharacter& Actor, AActor& Target, bool bTrade)
{
	const auto* Selection = FindComponentByClass<UFOLDSelectionComponent>();
	return IsLocalController() && Selection && Selection->GetSelected() == &Actor && !IsInteractionBlocked()
		&& UFOLDCharacterScreen::OpenExchange(*this, Actor, Target, bTrade);
}

void AFOLDPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController() || IsValid(PlayerView)) return;
	const auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	const auto* Experience = Manager ? Manager->GetExperience() : nullptr;
	if (!Experience || !Experience->bEnablePlayerControls) return;
	if (!Experience->ControllerConfig || !Experience->ControllerConfig->IsUsable())
	{
		UE_LOG(LogFOLDWorld, Error, TEXT("Missing controller configuration in %s"), *Experience->GetPathName());
		return;
	}
	InitializeControls(*Experience->ControllerConfig);
}

void AFOLDPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (IsValid(PlayerView) && PlayerView->GetOwner() == this) PlayerView->Destroy();
	PlayerView = nullptr;
	Super::EndPlay(Reason);
}

void AFOLDPlayerController::InitializeControls(const UPlayerControllerConfig& Config)
{
	auto* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput) return;

	const AActor* PlayerActor = UFOLDStatics::GetPlayerCharacter(GetWorld());
	const FTransform InitialView = PlayerActor ? PlayerActor->GetActorTransform() : FTransform::Identity;
	FActorSpawnParameters Params;
	Params.Owner = this;
	PlayerView = GetWorld()->SpawnActor<APlayerView>(InitialView.GetLocation(), InitialView.Rotator(), Params);
	if (!PlayerView) return;
	bAutoManageActiveCameraTarget = false;
	SetViewTarget(PlayerView);

	auto* Handler = NewObject<UFOLDInputComponent>(this, Config.InputHandlerClass);
	Handler->RegisterComponent();
	Handler->Initialize(EnhancedInput, Config.InputConfig);

	auto* Cursor = NewObject<UFOLDCursorComponent>(this, Config.CursorContextClass);
	Cursor->RegisterComponent();
	auto* CursorController = NewObject<UCursorController>(this,
		Config.CursorController ? Config.CursorController.Get() : UCursorController::StaticClass());
	CursorController->RegisterComponent();
	CursorController->Init(Config.CursorWidget, Config.CursorIcons);
}
