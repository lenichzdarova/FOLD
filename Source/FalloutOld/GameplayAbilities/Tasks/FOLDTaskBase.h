#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Abilities/Tasks/AbilityTask.h"
#include "AITypes.h"
#include "Navigation/PathFollowingComponent.h"
#include "FOLDTaskBase.generated.h"

// A single ability-owned path request. Only Activate may start movement.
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

private:
	void OnMoveComplete(FAIRequestID Request, const FPathFollowingResult& Result);
	void Finish(bool bSuccess);

	TWeakObjectPtr<UPathFollowingComponent> Following;
	FDelegateHandle Listener;
	FAIRequestID RequestID = FAIRequestID::InvalidRequest;
	bool bFinished = false;
};
