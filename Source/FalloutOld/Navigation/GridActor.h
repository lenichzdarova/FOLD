#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GridActor.generated.h"

class UStaticMeshComponent;

// Serialized parent of BP_GridActor. The existing levels own the mesh and its collision.
UCLASS(Blueprintable, BlueprintType)
class FALLOUTOLD_API AGridActor : public AActor
{
	GENERATED_BODY()

public:
	AGridActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Grid")
	TObjectPtr<UStaticMeshComponent> GridMesh;
};
