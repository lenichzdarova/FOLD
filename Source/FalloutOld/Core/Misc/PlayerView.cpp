#include "Core/Misc/PlayerView.h"
#include "Camera/CameraComponent.h"

APlayerView::APlayerView()
{

	PrimaryActorTick.bCanEverTick = true;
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
	if(RotationDelta!=0)
	{
		Rotate();
	}
}

void APlayerView::Move(FVector2D Value)
{
	Value *= MoveSensitivity;
	FVector Offset{Value.X, Value.Y, 0};
	AddActorLocalOffset(Offset);
}

void APlayerView::SetRotation(float value)
{
	if(RotationDelta == 0)
	{
		RotationDelta = value * RotationValue;
	}
}

void APlayerView::Rotate()
{
	FRotator rotator = GetActorRotation();
	float currentRotationValue = FMath::Lerp(0,RotationDelta,0.05f);
	if(RotationDelta < 0)
	{
		currentRotationValue = FMath::Clamp(currentRotationValue, RotationDelta,-MinRotationValueAbs);
	}
	else
	{
		currentRotationValue = FMath::Clamp(currentRotationValue, MinRotationValueAbs,RotationDelta);
	}
	if((FMath::Abs(RotationDelta) - FMath::Abs(currentRotationValue)) < 0)
	{
		currentRotationValue = RotationDelta;
	}
	rotator.Add(0,currentRotationValue,0);
	SetActorRotation(rotator);
	RotationDelta -= currentRotationValue;
}
