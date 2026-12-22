#include "GameplayActors/Doors/DoorRotationCurveBehaviour.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

UDoorRotationCurveBehaviour::UDoorRotationCurveBehaviour()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UDoorRotationCurveBehaviour::BeginPlay()
{
	Super::BeginPlay();
	if (Curve) Curve->GetTimeRange(MinTime, MaxTime);
}

void UDoorRotationCurveBehaviour::StartOpen()
{
	if (!Curve) return;
	CurrentTime = MinTime;
	auto& TimerManager = GetWorld()->GetTimerManager();
	TimerManager.SetTimer(TimerHandle, this, &UDoorRotationCurveBehaviour::HandleOpen, FMath::Max(0.001f, GetWorld()->GetDeltaSeconds()), true);
}

void UDoorRotationCurveBehaviour::StartClose()
{
	if (!Curve) return;
	CurrentTime = MaxTime;
	auto& TimerManager = GetWorld()->GetTimerManager();
	TimerManager.SetTimer(TimerHandle, this, &UDoorRotationCurveBehaviour::HandleClose, FMath::Max(0.001f, GetWorld()->GetDeltaSeconds()), true);
}

void UDoorRotationCurveBehaviour::SetCurrentState(bool bIsOpen)
{
	if (!Curve) return;
	GetWorld()->GetTimerManager().ClearTimer(TimerHandle);
	CurrentTime = bIsOpen ? MaxTime : MinTime;
	RotateDoorMesh();
}

void UDoorRotationCurveBehaviour::HandleOpen()
{
	auto TimeDelta = GetWorld()->GetDeltaSeconds();
	CurrentTime += TimeDelta;
	bool isFinished = false;
	if (CurrentTime >= MaxTime)
	{
		CurrentTime = MaxTime;
		isFinished = true;
	}
	RotateDoorMesh();
	if (isFinished)
	{
		GetWorld()->GetTimerManager().ClearTimer(TimerHandle);
		OnEvaluationComplete.Broadcast();
	}
}

void UDoorRotationCurveBehaviour::HandleClose()
{
	auto TimeDelta = GetWorld()->GetDeltaSeconds();
	CurrentTime -= TimeDelta;
	bool isFinished = false;
	if (CurrentTime <= MinTime)
	{
		CurrentTime = MinTime;
		isFinished = true;
	}
	RotateDoorMesh();
	if (isFinished)
	{
		GetWorld()->GetTimerManager().ClearTimer(TimerHandle);
		OnEvaluationComplete.Broadcast();
	}
}

FRotator UDoorRotationCurveBehaviour::ConvertVectorToRotator(const FVector& InVector)
{
	return FRotator {InVector.Y, InVector.Z, InVector.X};
}

void UDoorRotationCurveBehaviour::RotateDoorMesh()
{
	FVector CurveValue = Curve->GetVectorValue(CurrentTime);
	FRotator Rotator = ConvertVectorToRotator(CurveValue);
	if (!DoorSceneComponent)
	{
		DoorSceneComponent = GetOwner()->GetComponentByClass<UStaticMeshComponent>();
	}
	if (DoorSceneComponent) DoorSceneComponent->SetRelativeRotation(Rotator);
}
