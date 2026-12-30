#include "GameplayAbilities/Tasks/FOLDTaskBase.h"

#include "AIController.h"
#include "CollisionShape.h"
#include "Core/FOLDLog.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "Entities/FOLDEntity.h"
#include "Entities/FOLDEntityProvider.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Pawn.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Engine/World.h"
#include "Navigation/FOLDNavigationSubsystem.h"

namespace
{
	const FFOLDSubgroup* LedGroup(APawn* Pawn, const UFOLDParty* Party)
	{
		if (!Party || !IsValid(Pawn)) return nullptr;
		const auto* Instance = IFOLDEntityProvider::Find(Pawn);
		if (!Instance) return nullptr;
		const FGuid ID = Instance->GetInstanceID();
		const auto* Group = Party->GetOrder().Find(ID);
		return Group && Group->Leader == ID ? Group : nullptr;
	}

	// RVO can oscillate between two stationary neighbours when the gap is narrower
	// than a capsule. Check the approach and the exit before taking one tangent.
	TOptional<FVector> Departure(AAIController& AI, const UFOLDNavigationSubsystem& Nav, const FVector& Goal,
		const UFOLDParty& Party, const FFOLDSubgroup& Group)
	{
		APawn* Pawn = AI.GetPawn();

		const FVector Feet = Pawn->GetNavAgentLocation();
		const double Radius = Pawn->GetSimpleCollisionRadius();
		const double Distance = FVector::Dist2D(Feet, Goal);
		if (Radius <= 0. || Distance < 4. * Radius) return {};
		const FVector Start = Pawn->GetActorLocation();
		const FVector Forward = (Goal - Feet).GetSafeNormal2D();
		const FCollisionObjectQueryParams Agents(ECC_Pawn);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FOLDDeparture), false, Pawn);
		// A member moving into formation can temporarily mask a stationary group on
		// the initial sweep. They yield at runtime and must not hide that obstacle.
		for (FGuid Member : Group.Members)
		{
			if (Member == Group.Leader) continue;
			if (auto* Follower = UFOLDStatics::PartyActor(Pawn, Member))
				Params.AddIgnoredActor(Follower);
		}
		const auto Shape = FCollisionShape::MakeSphere(Radius);
		const auto* World = Pawn->GetWorld();
		FHitResult Hit;
		if (!World->SweepSingleByObjectType(Hit, Start, Start + Forward * FMath::Min(5. * Radius, Distance),
			FQuat::Identity, Agents, Shape, Params)) return {};
		auto* Blocker = Cast<APawn>(Hit.GetActor());
		if (!Blocker || !Blocker->GetVelocity().IsNearlyZero(5.)) return {};
		// Distant followers can yield. Only anticipate another stationary group leader.
		if (Hit.Distance > Radius)
		{
			const auto* Other = IFOLDEntityProvider::Find(Blocker);
			const auto* Chain = Other ? Party.GetOrder().Find(Other->GetInstanceID()) : nullptr;
			if (!Chain || Chain->Leader != Other->GetInstanceID()) return {};
		}
		const FVector Normal = (Start - Blocker->GetActorLocation()).GetSafeNormal2D();
		if (FVector::DotProduct(Normal, Forward) > -.65) return {};
		const FVector Side(-Normal.Y, Normal.X, 0.);
		const double Preferred = FVector::DotProduct(Side, Forward) < 0. ? -1. : 1.;
		const double Spacing = Radius + Blocker->GetSimpleCollisionRadius();
		// Near contact, step away first. With room to turn, aim past the obstacle's
		// centre line so that the following leg doesn't cut back into the same gap.
		const bool bTouching = Hit.Distance <= Radius;
		const FVector Lift = Start - Feet;
		const FVector Centre = bTouching ? Feet + Normal * (.25 * Spacing) : Blocker->GetNavAgentLocation();
		const double Width = bTouching ? 1.65 : 2.1;
		for (double Sign : {Preferred, -Preferred})
		{
			FVector Desired = Centre + Side * (Sign * Width * Spacing);
			Desired.Z = Feet.Z;
			FVector Out;
			if (!Nav.FormationSlot(AI, Feet, Desired, Out, true)) continue;
			if (!bTouching && World->SweepTestByObjectType(Start, Out + Lift, FQuat::Identity,
				Agents, Shape, Params)) continue;
			const FVector Exit = Out + (Goal - Out).GetClampedToMaxSize(3. * Spacing);
			if (World->SweepTestByObjectType(Out + Lift, Exit + Lift, FQuat::Identity, Agents, Shape, Params)) continue;
			UE_LOG(LogFOLDAction, Verbose, TEXT("Detour %s around %s from %s via %s to %s"), *Pawn->GetName(),
				*Blocker->GetName(), *Feet.ToCompactString(), *Out.ToCompactString(), *Goal.ToCompactString());
			return Out;
		}
		UE_LOG(LogFOLDAction, Verbose, TEXT("No clear detour for %s around %s"), *Pawn->GetName(), *Blocker->GetName());
		return {};
	}
}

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
		const auto* Encounter = Pawn->GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
		if (!ASC || !Encounter || !Encounter->CanAct(Pawn)
			|| !FFOLDCostPlan(Plan.ActionPoints).CanAfford(*ASC))
		{
			Finish(false);
			return;
		}
		bReserved = Navigation->ReserveRoute(*this, Plan);
		if (!bReserved)
		{
			Finish(false);
			return;
		}
	}

	if (!bReserved && !MoveRequest.IsMoveToActorRequest() && InteractionRange <= 0.f)
	{
		const auto* Party = UFOLDStatics::GetPlayerParty(Controller);
		if (const auto* Group = LedGroup(Pawn, Party))
		{
			ClearancePoint = Departure(*Controller, *Navigation.Get(), MoveRequest.GetDestination(), *Party, *Group);
			bCanRetry = !ClearancePoint.IsSet();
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
		if (ClearancePoint.IsSet())
		{
			Leg.UpdateGoalLocation(ClearancePoint.GetValue());
			Leg.SetAcceptanceRadius(10.f);
		}
		if (bGrid)
		{
			if (!Plan.Steps.IsValidIndex(NextStep))
			{
				Finish(true);
				return;
			}
			const FVector Goal = Plan.Steps[NextStep];
			auto* ASC = Ability->GetAbilitySystemComponentFromActorInfo();
			if (!ASC || !FFOLDCostPlan(Plan.RemainingCost(NextStep)).CanAfford(*ASC)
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
		if (ClearancePoint.IsSet())
		{
			ClearancePoint.Reset();
			continue;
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
	if (bFinished || !Plan.Steps.IsValidIndex(NextStep)) return false;
	const int32 Points = Plan.CostForStep(NextStep++);
	if (Points == 0) return true;
	auto* ASC = Ability ? Ability->GetAbilitySystemComponentFromActorInfo() : nullptr;
	return ASC && FFOLDCostPlan(Points).TrySpend(*ASC) && !bFinished;
}

void UFOLDTaskBase::OnMoveComplete(FAIRequestID Request, const FPathFollowingResult& Result)
{
	if (bFinished || !RequestID.IsValid() || Request != RequestID) return;
	RequestID = FAIRequestID::InvalidRequest;
	if (ClearancePoint.IsSet() && (Result.IsSuccess() || Result.Code == EPathFollowingResult::Blocked))
	{
		ClearancePoint.Reset();
		StartNextMove();
	}
	else if (bCanRetry && Result.Code == EPathFollowingResult::Blocked && MoveController.IsValid()
		&& Navigation.IsValid() && !Navigation->IsInCombat())
	{
		bCanRetry = false;
		auto* Controller = MoveController.Get();
		const auto* Party = UFOLDStatics::GetPlayerParty(Controller);
		APawn* Pawn = Controller->GetPawn();
		const auto* Group = LedGroup(Pawn, Party);
		if (!Group)
		{
			Finish(false);
			return;
		}
		// Avoidance can steer the leader past a portal and leave the next segment
		// pointing into a wall. Even without a pawn to skirt, ask Recast once for
		// a fresh path from the actual position. Keep the original goal and filter.
		ClearancePoint = Departure(*Controller, *Navigation.Get(), MoveRequest.GetDestination(), *Party, *Group);
		UE_LOG(LogFOLDAction, Verbose, TEXT("Repath %s from %s to %s"), *Pawn->GetName(),
			*Pawn->GetNavAgentLocation().ToCompactString(), *MoveRequest.GetDestination().ToCompactString());
		StartNextMove();
	}
	else if (Result.IsSuccess() && !Plan.Steps.IsEmpty())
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
