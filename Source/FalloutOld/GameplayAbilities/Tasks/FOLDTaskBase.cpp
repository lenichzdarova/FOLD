#include "GameplayAbilities/Tasks/FOLDTaskBase.h"

#include "AIController.h"
#include "GameFramework/Pawn.h"

void UFOLDTaskBase::Activate()
{
	Super::Activate();
	APawn* Pawn = Ability ? Cast<APawn>(Ability->GetAvatarActorFromActorInfo()) : nullptr;
	AAIController* Controller = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	Following = Controller ? Controller->GetPathFollowingComponent() : nullptr;
	if (!Following.IsValid() || !MoveRequest.IsValid()
		|| (MoveRequest.IsMoveToActorRequest() && !IsValid(MoveRequest.GetGoalActor())))
	{
		Finish(false);
		return;
	}

	MoveRequest.SetAllowPartialPath(false);
	MoveRequest.SetUsePathfinding(true);
	MoveRequest.SetCanStrafe(true);
	const FPathFollowingRequestResult Result = Controller->MoveTo(MoveRequest);
	if (Result.Code != EPathFollowingRequestResult::RequestSuccessful)
	{
		Finish(Result.Code == EPathFollowingRequestResult::AlreadyAtGoal);
		return;
	}

	RequestID = Result.MoveId;
	Listener = Following->OnRequestFinished.AddUObject(this, &UFOLDTaskBase::OnMoveComplete);
}

void UFOLDTaskBase::OnMoveComplete(FAIRequestID Request, const FPathFollowingResult& Result)
{
	if (Request != RequestID) return;
	RequestID = FAIRequestID::InvalidRequest;
	Finish(Result.IsSuccess());
}

void UFOLDTaskBase::Finish(bool bSuccess)
{
	if (bFinished) return;
	bFinished = true;
	// EndAbility in the callback can synchronously tear down the task.
	FMoveFinished Notify = MoveTemp(OnFinished);
	const bool bNotify = ShouldBroadcastAbilityTaskDelegates();
	EndTask();
	if (bNotify) Notify.ExecuteIfBound(bSuccess);
}

void UFOLDTaskBase::OnDestroy(bool bInOwnerFinished)
{
	bFinished = true;
	OnFinished.Unbind();
	if (UPathFollowingComponent* Path = Following.Get())
	{
		Path->OnRequestFinished.Remove(Listener);
		if (RequestID.IsValid() && Path->GetCurrentRequestId() == RequestID)
		{
			Path->AbortMove(*this, FPathFollowingResultFlags::ForcedScript, RequestID);
		}
	}
	Super::OnDestroy(bInOwnerFinished);
}
