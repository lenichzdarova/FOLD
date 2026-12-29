#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "FOLDPartyArrival.generated.h"

// Placement is authored per entrance. Members are assigned slots in party order.
UCLASS()
class FALLOUTOLD_API AFOLDPartyArrival : public AActor
{
	GENERATED_BODY()

public:
	AFOLDPartyArrival();
	void ConfigureEntrance(FGameplayTag InRoleTag);
	void PlaceParty();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Arrival")
	TObjectPtr<UFOLDIdentityComponent> IDComponent;

	UPROPERTY(EditAnywhere, Category="Arrival")
	TArray<FVector> CompanionOffsets;
};
