#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Contracts/FOLDPlayMode.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "FOLDNavigationPreview.generated.h"

class AHUD;
class UFOLDCursorComponent;

// Local, read-only projection of the primary command. Never owns a reservation.
UCLASS()
class FALLOUTOLD_API UFOLDNavigationPreview : public UActorComponent
{
	GENERATED_BODY()

public:
	UFOLDNavigationPreview();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	void Draw(AHUD& HUD, float Width, float Height, float LeftMargin) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UFUNCTION()
	void ModeChanged(EFOLDPlayMode Previous, EFOLDPlayMode Current);
	void Clear();
	void UpdateArea(UFOLDNavigationSubsystem& Navigation, APawn& Pawn, double Now);
	void UpdateRoute(UFOLDNavigationSubsystem& Navigation, AAIController& Controller,
		const UFOLDCursorComponent& Cursor, double Now);

	UPROPERTY(EditDefaultsOnly, Category="Preview", meta=(ClampMin="1", ClampMax="16"))
	int32 PreviewRadius = 9;

	// Each expansion can check up to eight NavMesh edges and capsule sweeps.
	UPROPERTY(EditDefaultsOnly, Category="Preview", meta=(ClampMin="1", ClampMax="64"))
	int32 ExpansionsPerSearchPerFrame = 16;

	TWeakObjectPtr<APawn> Agent;
	FVector Origin = FVector::ZeroVector;
	uint32 Revision = 0;
	int32 Available = 0;
	int32 StepCost = 1;
	float CellSize = 0.f;

	FOLDGrid::FReachableArea PendingArea;
	TArray<FOLDGrid::FCell> DisplayedCells;
	double RefreshAreaAt = 0.;

	TWeakObjectPtr<AActor> Target;
	FVector Destination = FVector::ZeroVector;
	float Range = 0.f;
	bool bHasHover = false;
	FOLDGrid::FPathSearch Search;
	FOLDGrid::EPathStatus Status = FOLDGrid::EPathStatus::Searching;
	bool bSearching = false;
	FString CostLabel;
	FFOLDMovePlan Plan;
	double RefreshPathAt = 0.;
};
