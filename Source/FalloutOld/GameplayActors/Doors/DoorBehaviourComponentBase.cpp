#include "GameplayActors/Doors/DoorBehaviourComponentBase.h"

#include "Components/StaticMeshComponent.h"
#include "Curves/CurveVector.h"
#include "GameFramework/Actor.h"

UDoorBehaviourComponentBase::UDoorBehaviourComponentBase()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UDoorBehaviourComponentBase::BeginPlay()
{
	Super::BeginPlay();
	if (Curve) Curve->GetTimeRange(MinTime, MaxTime);
}

void UDoorBehaviourComponentBase::Start(bool bOpen)
{
	if (GetEvaluationTime() <= 0.f) return SetCurrentState(bOpen);
	bOpening = bOpen;
	CurrentTime = bOpen ? MinTime : MaxTime;
	SetComponentTickEnabled(true);
}

void UDoorBehaviourComponentBase::SetCurrentState(bool bOpen)
{
	SetComponentTickEnabled(false);
	CurrentTime = bOpen ? MaxTime : MinTime;
	Evaluate();
}

void UDoorBehaviourComponentBase::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	const float End = bOpening ? MaxTime : MinTime;
	CurrentTime = FMath::FInterpConstantTo(CurrentTime, End, DeltaTime, 1.f);
	if (CurrentTime != End) return Evaluate();
	SetComponentTickEnabled(false);
	Evaluate();
	OnEvaluationComplete.Broadcast();
}

void UDoorBehaviourComponentBase::Evaluate()
{
	if (!Curve) return;
	if (!DoorMesh.IsValid()) DoorMesh = GetOwner()->FindComponentByClass<UStaticMeshComponent>();
	if (auto* Mesh = DoorMesh.Get()) Apply(*Mesh, Curve->GetVectorValue(CurrentTime));
}
