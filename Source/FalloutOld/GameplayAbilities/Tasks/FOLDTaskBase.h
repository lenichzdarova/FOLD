#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Abilities/Tasks/AbilityTask.h"
#include "AITypes.h"
#include "Navigation/PathFollowingComponent.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "FOLDTaskBase.generated.h"

class AAIController;

// One command owns one live path request, even when crossing several combat cells.
UCLASS(Abstract)
class FALLOUTOLD_API UFOLDTaskBase : public UAbilityTask
{
	GENERATED_BODY()

public:
	DECLARE_DELEGATE_OneParam(FMoveFinished, bool);
	FMoveFinished OnFinished;

	virtual void Activate() override;

protected:
	virtual void OnDestroy(bool bInOwnerFinished) override;
	FAIMoveRequest MoveRequest;
	float InteractionRange = 0.f;

private:
	void StartNextMove();
	bool PayForStep();
	void OnMoveComplete(FAIRequestID Request, const FPathFollowingResult& Result);
	void Finish(bool bSuccess);

	TWeakObjectPtr<UPathFollowingComponent> Following;
	TWeakObjectPtr<AAIController> MoveController;
	TWeakObjectPtr<UFOLDNavigationSubsystem> Navigation;
	FFOLDMovePlan Plan;
	TOptional<FVector> ClearancePoint;
	bool bCanRetry = false;
	bool bReserved = false;
	int32 NextStep = 0;
	FDelegateHandle Listener;
	FAIRequestID RequestID = FAIRequestID::InvalidRequest;
	bool bFinished = false;
};
