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

	virtual void MovePlayerActorsToSpawnZone();
};

// Placement is authored per entrance. Members are assigned slots in party order.
UCLASS()
class FALLOUTOLD_API AFOLDPartyArrival : public APlayerSpawnZone
{
	GENERATED_BODY()

public:
	AFOLDPartyArrival();
	void ConfigureEntrance(FGameplayTag InRoleTag);
	virtual void MovePlayerActorsToSpawnZone() override;

	UPROPERTY(EditAnywhere, Category="Arrival")
	TArray<FVector> CompanionOffsets;
};
