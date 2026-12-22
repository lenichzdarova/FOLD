#include "Navigation/FOLDNavigationSubsystem.h"

#include "AIController.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "AITypes.h"
#include "Character/FOLDCharacterExtensionComponent.h"
#include "Character/FOLDCharacterInstance.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Mechanics/Interaction/FOLDInteraction.h"
#include "NavFilters/NavigationQueryFilter.h"
#include "Navigation/FOLDGridPath.h"
#include "NavigationData.h"
#include "NavigationSystem.h"

namespace
{
	const UFOLDNavigationFragment& GetNavigationSettings(const APawn& Agent)
	{
		const auto* Extension = Agent.FindComponentByClass<UFOLDCharacterExtensionComponent>();
		const auto* Definition = Extension && Extension->Instance ? Extension->Instance->Definition.Get() : nullptr;
		if (Definition)
		{
			if (auto* Fragment = Cast<UFOLDNavigationFragment>(
				Definition->FindFragment(UFOLDNavigationFragment::StaticClass()))) return *Fragment;
		}
		return *GetDefault<UFOLDNavigationFragment>();
	}

	// All pointers live only for this synchronous query, including the agent's nav data.
	struct FFOLDAgentQuery
	{
		AAIController& Controller;
		APawn& Agent;
		const UFOLDNavigationFragment& Settings;
		UNavigationSystemV1* System;
		const ANavigationData* Data;
		TSubclassOf<UNavigationQueryFilter> Filter;
		FSharedConstNavQueryFilter QueryFilter;
		FVector Feet;
		float Radius = 0.f;
		float HalfHeight = 0.f;

		explicit FFOLDAgentQuery(AAIController& InController)
			: Controller(InController), Agent(*InController.GetPawn()), Settings(GetNavigationSettings(Agent)),
			  System(FNavigationSystem::GetCurrent<UNavigationSystemV1>(Agent.GetWorld())),
			  Data(System ? System->GetNavDataForProps(Agent.GetNavAgentPropertiesRef(), Agent.GetNavAgentLocation(), FVector::ZeroVector) : nullptr),
			  Filter(Settings.Filter ? Settings.Filter : Controller.GetDefaultNavigationFilterClass()),
			  Feet(Agent.GetNavAgentLocation())
		{
			if (Data) QueryFilter = UNavigationQueryFilter::GetQueryFilter(*Data, &Controller, Filter);
			Agent.GetSimpleCollisionCylinder(Radius, HalfHeight);
		}

		bool Project(const FVector& Desired, float Tolerance, FVector& Out) const
		{
			const float Height = Settings.MaxProjectionHeight;
			if (!Data || Desired.ContainsNaN() || !FMath::IsFinite(Tolerance) || Tolerance <= 0.f
				|| !FMath::IsFinite(Height) || Height <= 0.f) return false;
			FNavLocation Location;
			if (!System->ProjectPointToNavigation(Desired, Location, FVector(Tolerance, Tolerance, Height),
				Data, QueryFilter) || !FOLDGrid::AcceptProjection(Desired, Location.Location, Tolerance, Height)) return false;
			Out = Location.Location;
			return true;
		}

		bool ClearSegment(const FVector& From, const FVector& To) const
		{
			if (!Data || From.ContainsNaN() || To.ContainsNaN()) return false;
			FVector Obstruction;
			if (UNavigationSystemV1::NavigationRaycast(Agent.GetWorld(), From, To, Obstruction, Filter, &Controller))
				return false;

			// NavMesh does not always include moving pawns or the current door pose.
			const auto* Body = Cast<UPrimitiveComponent>(Agent.GetRootComponent());
			if (!Body || Radius <= 0.f || HalfHeight < Radius) return false;
			// Leave room for walkable steps above the straight segment between floor samples.
			const auto* Movement = Cast<UCharacterMovementComponent>(Agent.GetMovementComponent());
			const float StepHeight = Movement ? Movement->MaxStepHeight : 0.f;
			const float Trim = FMath::Clamp(StepHeight * 0.5f, 0.f, HalfHeight - Radius);
			const FVector Lift(0., 0., HalfHeight + Trim);
			const FCollisionQueryParams Params(SCENE_QUERY_STAT(FOLDGridMove), false, &Agent);
			return !Agent.GetWorld()->SweepTestByChannel(From + Lift, To + Lift, FQuat::Identity,
				Body->GetCollisionObjectType(), FCollisionShape::MakeCapsule(Radius, HalfHeight - Trim), Params,
				FCollisionResponseParams(Body->GetCollisionResponseToChannels()));
		}

		bool Step(const FVector& From, const FVector& Desired, FVector& Out) const
		{
			// Reject centers off the mesh, even if a nearby edge would be navigable.
			if (!Project(Desired, 1.f, Out) || FVector::DistSquared2D(Out, Desired) > 0.01) return false;
			Out.X = Desired.X;
			Out.Y = Desired.Y;
			return ClearSegment(From, Out);
		}
	};
}

void UFOLDNavigationSubsystem::SetCombatMode(bool bEnabled)
{
	if (auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>())
	{
		Modes->SetMode(bEnabled ? EFOLDPlayMode::Combat : EFOLDPlayMode::Exploration);
	}
}

bool UFOLDNavigationSubsystem::IsInCombat() const
{
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	return Modes && Modes->IsInCombat();
}

bool UFOLDNavigationSubsystem::FindCombatPath(APawn* Agent, FVector Destination, TArray<FVector>& OutPoints) const
{
	OutPoints.Reset();
	auto* Controller = IsValid(Agent) ? Cast<AAIController>(Agent->GetController()) : nullptr;
	if (!IsInCombat() || !Controller || Controller->GetPawn() != Agent) return false;
	FAIMoveRequest Request(Destination);
	return PrepareMove(*Controller, Request, 0.f, OutPoints);
}

bool UFOLDNavigationSubsystem::PrepareMove(AAIController& Controller, FAIMoveRequest& Request,
	float InteractionRange, TArray<FVector>& OutSteps) const
{
	OutSteps.Reset();
	if (!IsValid(Controller.GetPawn()) || Controller.GetWorld() != GetWorld() || !Request.IsValid()) return false;
	const bool bApproach = Request.IsMoveToActorRequest();
	AActor* Target = bApproach ? Request.GetGoalActor() : nullptr;
	if (bApproach && (!IsValid(Target) || Target->GetWorld() != GetWorld()
		|| !FMath::IsFinite(InteractionRange) || InteractionRange <= 0.f)) return false;

	const FFOLDAgentQuery Query(Controller);
	if (!Query.Data || Query.Feet.ContainsNaN() || Request.GetDestination().ContainsNaN()) return false;
	Request.SetNavigationFilter(Query.Filter);
	Request.SetAllowPartialPath(false);
	Request.SetUsePathfinding(true);
	Request.SetCanStrafe(true);
	Request.SetReachTestIncludesAgentRadius(false);
	if (!IsInCombat())
	{
		if (bApproach)
		{
			// Keep the actor as a moving goal. The interaction validates reach on arrival.
			Request.SetAcceptanceRadius(FMath::Max(1.f, InteractionRange * 0.6f));
			return true;
		}
		FVector Projected;
		if (!Query.Project(Request.GetGoalLocation(), Query.Settings.ClickRadius, Projected)) return false;
		Request.SetGoalLocation(Projected);
		Request.SetProjectGoalLocation(false);
		Request.SetRequireNavigableEndLocation(true);
		Request.SetAcceptanceRadius(1.f);
		return true;
	}

	if (!FMath::IsFinite(CellSize) || CellSize < 10.f || MaxExpandedCells <= 0) return false;
	// A free-roaming pawn can enter combat next to a wall with its cell center off mesh.
	const FVector Center = FOLDGrid::Center(Query.Feet, CellSize);
	FVector Start = FVector::ZeroVector;
	if (!Query.Step(Query.Feet, Center, Start))
	{
		const FVector Directions[] = {FVector(1, 0, 0), FVector(0, 1, 0), FVector(-1, 0, 0), FVector(0, -1, 0)};
		double BestDistance = TNumericLimits<double>::Max();
		for (const FVector& Direction : Directions)
		{
			FVector Candidate;
			if (!Query.Step(Query.Feet, Center + Direction * CellSize, Candidate)) continue;
			const double Distance = FVector::DistSquared(Query.Feet, Candidate);
			if (Distance < BestDistance)
			{
				Start = Candidate;
				BestDistance = Distance;
			}
		}
		if (BestDistance == TNumericLimits<double>::Max()) return false;
	}
	FVector Goal = FVector::ZeroVector;
	if (!bApproach && !Query.Project(FOLDGrid::Center(Request.GetGoalLocation(), CellSize), 1.f, Goal)) return false;

	const FVector AgentOffset = Query.Agent.GetActorLocation() - Query.Feet;
	const FBox TargetBounds = bApproach ? Target->GetComponentsBoundingBox(false) : FBox(ForceInit);
	const auto Step = [&Query](const FVector& From, const FVector& Desired, FVector& Next)
	{
		return Query.Step(From, Desired, Next);
	};
	const auto IsGoal = [&](const FVector& Point)
	{
		if (bApproach) return FOLDInteraction::InReachFrom(&Query.Agent, Target, Point + AgentOffset, InteractionRange);
		return Point.Equals(Goal, 2.);
	};
	const auto Estimate = [&](const FVector& Point) -> double
	{
		if (!bApproach) return FVector::Dist2D(Point, Goal);
		if (!TargetBounds.IsValid) return 0.;
		const FVector Origin = Point + AgentOffset;
		return FMath::Max(0., FVector::Dist(Origin, TargetBounds.GetClosestPointTo(Origin)) - InteractionRange);
	};
	return FOLDGrid::FindPath(Start, CellSize, FMath::Min(MaxExpandedCells, 4096), Step, IsGoal, Estimate, OutSteps);
}

bool UFOLDNavigationSubsystem::CanTakeStep(AAIController& Controller, const FVector& Destination) const
{
	if (!IsInCombat() || !IsValid(Controller.GetPawn()) || Controller.GetWorld() != GetWorld()) return false;
	const FFOLDAgentQuery Query(Controller);
	FVector CurrentFloor;
	if (!Query.Step(Query.Feet, Destination, CurrentFloor) || !Destination.Equals(CurrentFloor, 2.)) return false;

	const FVector From = FOLDGrid::Center(Query.Feet, CellSize);
	const double DX = FMath::Abs(From.X - Destination.X);
	const double DY = FMath::Abs(From.Y - Destination.Y);
	if (FMath::Max(DX, DY) > CellSize + 1.) return false;
	if (DX <= 1. || DY <= 1.) return true;
	// Recheck corner clearance if another pawn entered an adjacent cell since planning.
	FVector Side;
	return Query.Step(Query.Feet, FVector(From.X, Destination.Y, From.Z), Side)
		&& Query.Step(Query.Feet, FVector(Destination.X, From.Y, From.Z), Side);
}
