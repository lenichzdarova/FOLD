#include "Core/Misc/PlayerView.h"
#include "Camera/CameraComponent.h"

APlayerView::APlayerView()
{

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("RootComponent"));

	//SpringArm setup
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArmComponent"));
	SpringArm->TargetArmLength = DefaultArmLength;
	SpringArm->SetupAttachment(RootComponent);
	SpringArm->bDoCollisionTest = false;

	//Camera setup
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("CameraComponent"));
	Camera->SetupAttachment(SpringArm,SpringArm->SocketName);

	FRotator rotator = FRotator::ZeroRotator;
	rotator.Pitch = DefaultViewAngle;
	SpringArm->SetWorldRotation(rotator);
	RotationDelta = 0.f;
}

void APlayerView::BeginPlay()
{
	Super::BeginPlay();
	FRotator defaultRotation{0,45,0};
	SetActorRotation(defaultRotation);
}

void APlayerView::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const float Step = FMath::FInterpConstantTo(0.f, RotationDelta, DeltaTime, 180.f);
	AddActorWorldRotation(FRotator(0, Step, 0));
	RotationDelta -= Step;
	if (FMath::IsNearlyZero(RotationDelta))
	{
		RotationDelta = 0.f;
		SetActorTickEnabled(false);
	}
}

void APlayerView::Move(FVector2D Value)
{
	Value *= MoveSensitivity;
	AddActorLocalOffset(FVector(Value.X, Value.Y, 0));
}

void APlayerView::SetRotation(float Value)
{
	if (RotationDelta != 0.f || !FMath::IsFinite(Value) || FMath::IsNearlyZero(Value)) return;
	RotationDelta = Value * RotationValue;
	SetActorTickEnabled(true);
}
