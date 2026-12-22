#include "Travel/PlayerSpawnZone.h"

#include "Core/Misc/FOLDStatics.h"

APlayerSpawnZone::APlayerSpawnZone()
{
	PrimaryActorTick.bCanEverTick = false;
	IDComponent = CreateDefaultSubobject<UFOLDIdentityComponent>(TEXT("IDComponent"));
}

void APlayerSpawnZone::MovePlayerActorsToSpawnZone()
{
	if (AActor* Actor = UFOLDStatics::GetPlayerCharacter(GetWorld()))
	{
		Actor->SetActorLocation(GetActorLocation());
	}
}
