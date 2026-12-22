#pragma once

#include "CoreMinimal.h"
#include "GameplayActors/Doors/DoorBehaviourComponentBase.h"
#include "Components/ActorComponent.h"
#include "Curves/CurveVector.h"
#include "DoorRotationCurveBehaviour.generated.h"

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class FALLOUTOLD_API UDoorRotationCurveBehaviour : public UDoorBehaviourComponentBase
{
	GENERATED_BODY()

public:

	UDoorRotationCurveBehaviour();

protected:

	virtual void BeginPlay() override;

	//door behavior
public:
	virtual void StartOpen() override;
	virtual void StartClose() override;
	virtual void SetCurrentState(bool bIsOpen) override;
	virtual float GetEvaluationTime() override { return MaxTime - MinTime; }

private:
	float MinTime = 0;
	float MaxTime = 0;
	float CurrentTime = 0;
	FTimerHandle TimerHandle;
	UPROPERTY(EditAnywhere)
	UCurveVector* Curve;
	UPROPERTY()
	USceneComponent* DoorSceneComponent = nullptr;

	FRotator ConvertVectorToRotator(const FVector& InVector);
	void RotateDoorMesh();
	void HandleOpen();
	void HandleClose();
};
