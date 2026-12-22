#pragma once

#include "CoreMinimal.h"
#include "Entities/FOLDEntity.h"
#include "Subsystems/WorldSubsystem.h"
#include "FOLDNavigationSubsystem.generated.h"

class AAIController;
class APawn;
class UNavigationQueryFilter;
struct FAIMoveRequest;

// Optional on FOLDCharacterDefinition. Cell size belongs to the world, not to an agent.
UCLASS(meta=(DisplayName="Navigation"))
class FALLOUTOLD_API UFOLDNavigationFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Navigation", meta=(ClampMin="1", Units="cm"))
	float ClickRadius = 40.f;

	UPROPERTY(EditDefaultsOnly, Category="Navigation", meta=(ClampMin="1", Units="cm"))
	float MaxProjectionHeight = 50.f;

	UPROPERTY(EditDefaultsOnly, Category="Navigation")
	TSubclassOf<UNavigationQueryFilter> Filter;
};

UCLASS(Config=Game, BlueprintType)
class FALLOUTOLD_API UFOLDNavigationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Navigation")
	void SetCombatMode(bool bEnabled);

	UFUNCTION(BlueprintPure, Category="Navigation")
	bool IsInCombat() const { return bCombat; }

	// The first point is the center of the starting cell. Never returns a partial route.
	UFUNCTION(BlueprintCallable, BlueprintPure=false, Category="Navigation")
	bool FindCombatPath(APawn* Agent, FVector Destination, TArray<FVector>& OutPoints) const;

	DECLARE_MULTICAST_DELEGATE(FModeChanged);
	FModeChanged OnModeChanged;

	bool PrepareMove(AAIController& Controller, FAIMoveRequest& Request, float InteractionRange,
		TArray<FVector>& OutSteps) const;
	bool CanTakeStep(AAIController& Controller, const FVector& Destination) const;

private:
	UPROPERTY(Config)
	float CellSize = 100.f;

	UPROPERTY(Config)
	int32 MaxExpandedCells = 512;

	bool bCombat = false;
};
