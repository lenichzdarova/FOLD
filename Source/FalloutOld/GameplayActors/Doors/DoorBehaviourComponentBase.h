#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DoorBehaviourComponentBase.generated.h"

class UCurveVector;
class UStaticMeshComponent;

UCLASS(Abstract, ClassGroup=(Custom))
class FALLOUTOLD_API UDoorBehaviourComponentBase : public UActorComponent
{
	GENERATED_BODY()

public:
	UDoorBehaviourComponentBase();
	void Start(bool bOpen);
	void SetCurrentState(bool bOpen);
	float GetEvaluationTime() const { return MaxTime - MinTime; }

	DECLARE_MULTICAST_DELEGATE(FOnEvaluationComplete);
	FOnEvaluationComplete OnEvaluationComplete;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	virtual void Apply(UStaticMeshComponent& Mesh, const FVector& Value) PURE_VIRTUAL(UDoorBehaviourComponentBase::Apply,);

private:
	UPROPERTY(EditAnywhere, Category="Door")
	TObjectPtr<UCurveVector> Curve;
	TWeakObjectPtr<UStaticMeshComponent> DoorMesh;
	float MinTime = 0.f;
	float MaxTime = 0.f;
	float CurrentTime = 0.f;
	bool bOpening = false;
	void Evaluate();
};
