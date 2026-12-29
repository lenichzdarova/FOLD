#include "GameplayActors/Doors/DoorRotationCurveBehaviour.h"
#include "Components/StaticMeshComponent.h"

void UDoorRotationCurveBehaviour::Apply(UStaticMeshComponent& Mesh, const FVector& Value)
{
	Mesh.SetRelativeRotation(FRotator(Value.Y, Value.Z, Value.X));
}
