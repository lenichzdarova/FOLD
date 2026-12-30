#include "PlayerController/FOLDPlayerController.h"
#include "GameplayActors/FOLDCharacter.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "UI/FOLDStartMenu.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Core/FOLDGameplayTags.h"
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
#include "PlayerController/FOLDPlayerView.h"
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

bool AFOLDPlayerController::ConfirmGroupTravel(TFunction<void()> Accept)
{
	auto* Root = UPrimaryGameLayout::GetPrimaryGameLayout(this);
	auto* Layer = Root ? Root->GetLayerWidget(FOLDTags::LayerGame) : nullptr;
	auto* HUDLayer = Layer ? Layer->GetActiveWidget() : nullptr;
	if (!HUDLayer || IsInteractionBlocked() || !HUDLayer->IsActivated()) return false;
	UFOLDRetroConfirm::Ask(*HUDLayer,TEXT("ПЕРЕЙТИ ВСЕМ ОТРЯДОМ?"),
		TEXT("Все группы покинут эту локацию."), MoveTemp(Accept));
	return IsInteractionBlocked();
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
	PlayerView = GetWorld()->SpawnActor<AFOLDPlayerView>(InitialView.GetLocation(), FRotator(0., 45., 0.), Params);
	if (!PlayerView) return;
	PlayerView->SetPanSpeed(Config.CameraSpeed);
	bAutoManageActiveCameraTarget = false;
	SetViewTarget(PlayerView);

	auto* Handler = NewObject<UFOLDInputComponent>(this, Config.InputHandlerClass);
	Handler->RegisterComponent();
	Handler->Initialize(EnhancedInput, Config.InputConfig);

	auto* Cursor = NewObject<UFOLDCursorComponent>(this, Config.CursorContextClass);
	Cursor->RegisterComponent();
	Cursor->Initialize(Config);
}
