#include "PlayerController/FOLDPlayerView.h"

#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"

AFOLDPlayerView::AFOLDPlayerView()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("RootComponent")));

	auto* Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArmComponent"));
	Arm->SetupAttachment(GetRootComponent());
	Arm->TargetArmLength = 1300.f;
	Arm->bDoCollisionTest = false;
	Arm->SetRelativeRotation(FRotator(-50., 0., 0.));
	auto* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("CameraComponent"));
	Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
}

void AFOLDPlayerView::SetPanSpeed(float CentimetersPerSecond)
{
	if (FMath::IsFinite(CentimetersPerSecond) && CentimetersPerSecond > 0.f) PanSpeed = CentimetersPerSecond;
}

void AFOLDPlayerView::Pan(FVector2D Input, float DeltaSeconds)
{
	if (Input.ContainsNaN() || !FMath::IsFinite(DeltaSeconds) || DeltaSeconds <= 0.f) return;
	const FVector Direction = FVector(Input, 0.).GetClampedToMaxSize(1.);
	AddActorLocalOffset(Direction * PanSpeed * DeltaSeconds);
}

void AFOLDPlayerView::Turn(float Input)
{
	if (RemainingYaw != 0.f || !FMath::IsFinite(Input) || FMath::IsNearlyZero(Input)) return;
	RemainingYaw = Input > 0.f ? -90.f : 90.f;
	SetActorTickEnabled(true);
}

void AFOLDPlayerView::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Step = FMath::FInterpConstantTo(0.f, RemainingYaw, DeltaSeconds, 180.f);
	AddActorWorldRotation(FRotator(0., Step, 0.));
	RemainingYaw -= Step;
	if (FMath::IsNearlyZero(RemainingYaw))
	{
		RemainingYaw = 0.f;
		SetActorTickEnabled(false);
	}
}
