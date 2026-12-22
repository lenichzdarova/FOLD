#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "PlayerSpawnZone.generated.h"

UCLASS(Abstract)
class FALLOUTOLD_API APlayerSpawnZone : public AActor
{
	GENERATED_BODY()

public:

	APlayerSpawnZone();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "ID", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UFOLDIdentityComponent> IDComponent;

	void MovePlayerActorsToSpawnZone();
};
