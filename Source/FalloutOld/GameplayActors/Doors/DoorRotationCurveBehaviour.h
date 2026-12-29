#pragma once

#include "CoreMinimal.h"
#include "GameplayActors/Doors/DoorBehaviourComponentBase.h"
#include "DoorRotationCurveBehaviour.generated.h"

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class FALLOUTOLD_API UDoorRotationCurveBehaviour : public UDoorBehaviourComponentBase
{
	GENERATED_BODY()

private:
	virtual void Apply(UStaticMeshComponent& Mesh, const FVector& Value) override;
};
