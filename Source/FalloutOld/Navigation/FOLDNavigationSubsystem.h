#pragma once

#include "CoreMinimal.h"
#include "Entities/FOLDEntity.h"
#include "Navigation/FOLDGridPath.h"
#include "Navigation/FOLDGridReservations.h"
#include "Subsystems/WorldSubsystem.h"
#include "FOLDNavigationSubsystem.generated.h"

class AAIController;
class APawn;
class UNavigationQueryFilter;
struct FAIMoveRequest;

namespace FOLDNavigation
{
	float ApproachTolerance(const FBox& Bounds, const FVector& Origin, float Range, float AgentRadius);

	// Try the nearest point on each side of an obstacle, closest side first.
	bool FindApproach(const FBox& Bounds, const FVector& Feet, float Offset,
		TFunctionRef<bool(const FVector&, FVector&)> Probe, FVector& Out);
}

// Transient, synchronous plan. No commands, transforms or AP change during planning.
struct FALLOUTOLD_API FFOLDCombatPlacement
{
	bool IsEmpty() const { return Entries.IsEmpty(); }

private:
	friend class UFOLDNavigationSubsystem;
	struct FEntry
	{
		TWeakObjectPtr<APawn> Agent;
		FVector Start;
		FOLDGrid::FPlacementClaim Claim;
	};
	TArray<FEntry> Entries;
};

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

	UPROPERTY(EditDefaultsOnly, Category="Navigation", meta=(ClampMin="1", ClampMax="1000"))
	int32 ActionPointsPerStep = 1;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDMovePlan
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Navigation")
	TArray<FVector> Steps;

	UPROPERTY(BlueprintReadOnly, Category="Navigation")
	int32 ActionPoints = 0;

	// Freeze the price of this route. Aligning with the current cell is free.
	void SetStepCosts(int32 PointsPerStep, bool bStartsInCurrentCell)
	{
		StepCost = PointsPerStep;
		FirstPaidStep = bStartsInCurrentCell ? 1 : 0;
		ActionPoints = RemainingCost(0);
	}

	int32 RemainingCost(int32 CompletedSteps) const
	{
		return FMath::Max(0, Steps.Num() - FMath::Max(FirstPaidStep, CompletedSteps)) * StepCost;
	}

	int32 CostForStep(int32 Index) const
	{
		return Steps.IsValidIndex(Index) && Index >= FirstPaidStep ? StepCost : 0;
	}

private:
	int32 StepCost = 0;
	int32 FirstPaidStep = 0;
};

UCLASS(Config=Game, BlueprintType)
class FALLOUTOLD_API UFOLDNavigationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category="Navigation")
	bool IsInCombat() const;

	UFUNCTION(BlueprintCallable, BlueprintPure=false, Category="Navigation")
	bool PlanCombatMove(APawn* Agent, FVector Destination, FFOLDMovePlan& OutPlan) const;

	// Compatibility with callers that only need the centers.
	UFUNCTION(BlueprintCallable, BlueprintPure=false, Category="Navigation")
	bool FindCombatPath(APawn* Agent, FVector Destination, TArray<FVector>& OutPoints) const;

	bool PlanCombatEntry(const TArray<APawn*>& Agents, FFOLDCombatPlacement& Out) const;

	bool ApplyCombatEntry(const FFOLDCombatPlacement& Plan) const;

	bool PrepareMove(AAIController& Controller, FAIMoveRequest& Request, float InteractionRange,
		FFOLDMovePlan& OutPlan) const;
	FOLDGrid::EPathStatus AdvanceCombatPath(AAIController& Controller, const FAIMoveRequest& Request,
		float InteractionRange, FOLDGrid::FPathSearch& Search, int32 Budget, FFOLDMovePlan& OutPlan) const;
	// Validate the full-width corridor relative to the leader, then the occupied end point.
	bool FormationSlot(AAIController& Controller, const FVector& Origin, const FVector& Desired,
		FVector& Out, bool bCheckOccupants) const;
	bool ReserveRoute(UObject& Owner, const FFOLDMovePlan& Plan);
	void ReleaseRoute(UObject& Owner) { Reservations.Release(Owner); }
	bool CanTakeStep(AAIController& Controller, const FVector& Destination, const UObject& Owner) const;

	float GetCellSize() const { return CellSize; }
	uint32 GetReservationRevision() const { return Reservations.GetRevision(); }
	int32 GetStepCost(const APawn& Agent) const;
	bool BeginArea(APawn& Agent, int32 MaxSteps, FOLDGrid::FReachableArea& Area) const;
	bool AdvanceArea(APawn& Agent, int32 Budget, FOLDGrid::FReachableArea& Area) const;

private:
	FOLDGrid::FReservations Reservations;
	bool HasValidGrid() const;
	void InvalidateRoutes();

	UPROPERTY(Config)
	float CellSize = 100.f;

	UPROPERTY(Config)
	int32 MaxExpandedCells = 512;

	UPROPERTY(Config)
	int32 CombatPlacementRings = 2;
};
