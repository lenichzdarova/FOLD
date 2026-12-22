#include "Navigation/GridActor.h"

#include "Components/StaticMeshComponent.h"

AGridActor::AGridActor()
{
	PrimaryActorTick.bCanEverTick = false;
	GridMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticMesh"));
	SetRootComponent(GridMesh);
}
