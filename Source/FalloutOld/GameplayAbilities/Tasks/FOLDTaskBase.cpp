#include "GameplayAbilities/Tasks/FOLDTaskBase.h"

#include "AIController.h"
#include "Combat/FOLDEncounter.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "Navigation/FOLDNavigationSubsystem.h"

void UFOLDTaskBase::Activate()
{
	Super::Activate();
	APawn* Pawn = Ability ? Cast<APawn>(Ability->GetAvatarActorFromActorInfo()) : nullptr;
	AAIController* Controller = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	MoveController = Controller;
	Following = Controller ? Controller->GetPathFollowingComponent() : nullptr;
	Navigation = Pawn && Pawn->GetWorld() ? Pawn->GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>() : nullptr;
	if (!Following.IsValid() || !Navigation.IsValid() ||
		!Navigation->PrepareMove(*Controller, MoveRequest, InteractionRange, Plan))
	{
		Finish(false);
		return;
	}

	if (!Plan.Steps.IsEmpty())
	{
		auto* ASC = Ability->GetAbilitySystemComponentFromActorInfo();
		const auto* Encounter = Pawn->GetWorld()->GetSubsystem<UFOLDEncounter>();
		if (!ASC || !Encounter || !Encounter->CanAct(Pawn)
			|| Plan.ActionPoints > FFOLDCostPlan::AvailableActionPoints(*ASC))
		{
			Finish(false);
			return;
		}
		StepCost = Navigation->GetStepCost(*Pawn);
		RemainingCost = Plan.ActionPoints;
		bReserved = Navigation->ReserveRoute(*this, Plan);
		if (!bReserved)
		{
			Finish(false);
			return;
		}
	}

	Listener = Following->OnRequestFinished.AddUObject(this, &UFOLDTaskBase::OnMoveComplete);
	StartNextMove();
}

void UFOLDTaskBase::StartNextMove()
{
	const bool bGrid = !Plan.Steps.IsEmpty();
	while (!bFinished)
	{
		auto* Controller = MoveController.Get();
		if (!Controller || !Ability || Controller->GetPawn() != Ability->GetAvatarActorFromActorInfo()
			|| !Following.IsValid() || !Navigation.IsValid() || Navigation->IsInCombat() != bGrid
			|| (MoveRequest.IsMoveToActorRequest() && !IsValid(MoveRequest.GetGoalActor())))
		{
			Finish(false);
			return;
		}

		FAIMoveRequest Leg = MoveRequest;
		if (bGrid)
		{
			if (!Plan.Steps.IsValidIndex(NextStep))
			{
				Finish(true);
				return;
			}
			const FVector Goal = Plan.Steps[NextStep++];
			auto* ASC = Ability->GetAbilitySystemComponentFromActorInfo();
			if (!ASC || RemainingCost > FFOLDCostPlan::AvailableActionPoints(*ASC)
				|| !Navigation->CanTakeStep(*Controller, Goal, *this))
			{
				Finish(false);
				return;
			}
			// A checked edge must not become an unrestricted detour around a new obstacle.
			Leg = FAIMoveRequest(Goal);
			Leg.SetUsePathfinding(false);
			Leg.SetProjectGoalLocation(false);
			Leg.SetAllowPartialPath(false);
			Leg.SetReachTestIncludesAgentRadius(false);
			Leg.SetReachTestIncludesGoalRadius(false);
			Leg.SetAcceptanceRadius(2.f);
			Leg.SetCanStrafe(true);
		}

		const FPathFollowingRequestResult Result = Controller->MoveTo(Leg);
		if (Result.Code == EPathFollowingRequestResult::RequestSuccessful)
		{
			if (bFinished)
			{
				// MoveTo may synchronously cancel a prior command and destroy this task.
				if (Following.IsValid() && Following->GetCurrentRequestId() == Result.MoveId)
					Following->AbortMove(*this, FPathFollowingResultFlags::ForcedScript, Result.MoveId);
				return;
			}
			RequestID = Result.MoveId;
			return;
		}
		if (Result.Code != EPathFollowingRequestResult::AlreadyAtGoal || !bGrid)
		{
			Finish(Result.Code == EPathFollowingRequestResult::AlreadyAtGoal);
			return;
		}
		if (!PayForStep()) Finish(false);
	}
}

bool UFOLDTaskBase::PayForStep()
{
	// A route may include the starting cell, which is free if the pawn was already centered.
	if (RemainingCost <= (Plan.Steps.Num() - NextStep) * StepCost) return true;
	auto* ASC = Ability ? Ability->GetAbilitySystemComponentFromActorInfo() : nullptr;
	if (!ASC || FFOLDCostPlan::AvailableActionPoints(*ASC) < StepCost) return false;
	RemainingCost -= StepCost;
	FFOLDCostPlan Cost;
	Cost.ActionPoints = StepCost;
	Cost.Spend(*ASC);
	return !bFinished;
}

void UFOLDTaskBase::OnMoveComplete(FAIRequestID Request, const FPathFollowingResult& Result)
{
	if (bFinished || !RequestID.IsValid() || Request != RequestID) return;
	RequestID = FAIRequestID::InvalidRequest;
	if (Result.IsSuccess() && !Plan.Steps.IsEmpty())
	{
		if (PayForStep()) StartNextMove();
		else Finish(false);
	}
	else Finish(Result.IsSuccess());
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
	if (bReserved && Navigation.IsValid())
	{
		Navigation->ReleaseRoute(*this);
		bReserved = false;
	}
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
