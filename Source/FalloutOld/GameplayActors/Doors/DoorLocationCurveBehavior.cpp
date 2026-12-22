#include "GameplayActors/Doors/DoorLocationCurveBehavior.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

UDoorLocationCurveBehavior::UDoorLocationCurveBehavior()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UDoorLocationCurveBehavior::BeginPlay()
{
	Super::BeginPlay();
	if (Curve) Curve->GetTimeRange(MinTime, MaxTime);
	DoorSceneComponent = GetOwner()->GetComponentByClass<UStaticMeshComponent>();
}

void UDoorLocationCurveBehavior::StartOpen()
{
	if (!Curve) return;
	CurrentTime = MinTime;
	auto& TimerManager = GetWorld()->GetTimerManager();
	TimerManager.SetTimer(TimerHandle, this, &UDoorLocationCurveBehavior::HandleOpen, FMath::Max(0.001f, GetWorld()->GetDeltaSeconds()), true);
}

void UDoorLocationCurveBehavior::StartClose()
{
	if (!Curve) return;
	CurrentTime = MaxTime;
	auto& TimerManager = GetWorld()->GetTimerManager();
	TimerManager.SetTimer(TimerHandle, this, &UDoorLocationCurveBehavior::HandleClose, FMath::Max(0.001f, GetWorld()->GetDeltaSeconds()), true);
}

void UDoorLocationCurveBehavior::SetCurrentState(bool bIsOpen)
{
	if (!Curve) return;
	GetWorld()->GetTimerManager().ClearTimer(TimerHandle);
	CurrentTime = bIsOpen ? MaxTime : MinTime;
	HandleDoorRelativeLocation();
}

void UDoorLocationCurveBehavior::HandleOpen()
{
	auto TimeDelta = GetWorld()->GetDeltaSeconds();
	CurrentTime += TimeDelta;
	bool isFinished = false;
	if (CurrentTime >= MaxTime)
	{
		CurrentTime = MaxTime;
		isFinished = true;
	}
	HandleDoorRelativeLocation();
	if (isFinished)
	{
		GetWorld()->GetTimerManager().ClearTimer(TimerHandle);
		OnEvaluationComplete.Broadcast();
	}
}

void UDoorLocationCurveBehavior::HandleClose()
{
	auto TimeDelta = GetWorld()->GetDeltaSeconds();
	CurrentTime -= TimeDelta;
	bool isFinished = false;
	if (CurrentTime <= MinTime)
	{
		CurrentTime = MinTime;
		isFinished = true;
	}
	HandleDoorRelativeLocation();
	if (isFinished)
	{
		GetWorld()->GetTimerManager().ClearTimer(TimerHandle);
		OnEvaluationComplete.Broadcast();
	}
}

void UDoorLocationCurveBehavior::HandleDoorRelativeLocation()
{
	if (!DoorSceneComponent)
	{
		DoorSceneComponent = GetOwner()->GetComponentByClass<UStaticMeshComponent>();
	}
	FVector CurveValue = Curve->GetVectorValue(CurrentTime);
	if (DoorSceneComponent) DoorSceneComponent->SetRelativeLocation(CurveValue);
}
