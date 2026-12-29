#include "GameplayActors/Doors/DoorLocationCurveBehavior.h"
#include "Components/StaticMeshComponent.h"

void UDoorLocationCurveBehavior::Apply(UStaticMeshComponent& Mesh, const FVector& Value)
{
	Mesh.SetRelativeLocation(Value);
}
