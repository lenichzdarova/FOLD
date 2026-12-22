#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Abilities/Tasks/AbilityTask.h"
#include "AITypes.h"
#include "Navigation/PathFollowingComponent.h"
#include "FOLDTaskBase.generated.h"

class AAIController;
class UFOLDNavigationSubsystem;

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
	void OnMoveComplete(FAIRequestID Request, const FPathFollowingResult& Result);
	void Finish(bool bSuccess);

	TWeakObjectPtr<UPathFollowingComponent> Following;
	TWeakObjectPtr<AAIController> MoveController;
	TWeakObjectPtr<UFOLDNavigationSubsystem> Navigation;
	TArray<FVector> Steps;
	int32 NextStep = 0;
	FDelegateHandle Listener;
	FAIRequestID RequestID = FAIRequestID::InvalidRequest;
	bool bFinished = false;
};
