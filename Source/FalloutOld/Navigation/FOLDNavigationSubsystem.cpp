#include "Navigation/FOLDNavigationSubsystem.h"
#include "Combat/FOLDCombatComponent.h"

#include "AIController.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "AITypes.h"
#include "Entities/FOLDEntityProvider.h"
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
#include "Subsystems/SubsystemCollection.h"

namespace
{
	const UFOLDNavigationFragment& GetNavigationSettings(const APawn& Agent)
	{
		const auto* Instance = IFOLDEntityProvider::Find(&Agent);
		const auto* Definition = Instance ? Instance->GetDefinition() : nullptr;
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

		const FOLDGrid::FReservations& Reservations;
		const UObject* Owner;

		FFOLDAgentQuery(AAIController& InController, const FOLDGrid::FReservations& InReservations,
			const UObject* InOwner = nullptr)
			: Controller(InController), Agent(*InController.GetPawn()), Settings(GetNavigationSettings(Agent)),
			  System(FNavigationSystem::GetCurrent<UNavigationSystemV1>(Agent.GetWorld())),
			  Data(System ? System->GetNavDataForProps(Agent.GetNavAgentPropertiesRef(), Agent.GetNavAgentLocation(), FVector::ZeroVector) : nullptr),
			  Filter(Settings.Filter ? Settings.Filter : Controller.GetDefaultNavigationFilterClass()),
			  Feet(Agent.GetNavAgentLocation()), Reservations(InReservations), Owner(InOwner)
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

		bool ClearSegment(const FVector& From, const FVector& To, bool bIgnorePawns = false) const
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
			FCollisionResponseParams Response(Body->GetCollisionResponseToChannels());
			if (bIgnorePawns) Response.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
			return !Agent.GetWorld()->SweepTestByChannel(From + Lift, To + Lift, FQuat::Identity,
				Body->GetCollisionObjectType(), FCollisionShape::MakeCapsule(Radius, HalfHeight - Trim), Params, Response);
		}

		bool Step(const FVector& From, const FVector& Desired, FVector& Out) const
		{
			// Reject centers off the mesh, even if a nearby edge would be navigable.
			if (!Project(Desired, 1.f, Out) || FVector::DistSquared2D(Out, Desired) > 0.01) return false;
			Out.X = Desired.X;
			Out.Y = Desired.Y;
			return !Reservations.IsBlocked(Out, Owner) && ClearSegment(From, Out);
		}

		bool PlacementTarget(const FVector& Desired, FVector& Target) const
		{
			FVector Surface;
			if (!Step(Feet, Desired, Surface)) return false;
			const auto* Body = Cast<UPrimitiveComponent>(Agent.GetRootComponent());
			auto* Movement = Cast<UCharacterMovementComponent>(Agent.GetMovementComponent());
			if (!Body || !Movement) return false;

			// Recast heights are quantized. Place the capsule at walking clearance
			// over the actual floor, preserving the offset from feet to actor origin.
			Target = Agent.GetActorLocation() + (Surface - Feet);
			const float Clearance = (UCharacterMovementComponent::MIN_FLOOR_DIST
				+ UCharacterMovementComponent::MAX_FLOOR_DIST) * 0.5f;
			Target.Z += Clearance;
			FFindFloorResult Floor;
			Movement->FindFloor(Target, Floor, false);
			if (!Floor.IsWalkableFloor()) return false;
			Target.Z += Clearance - Floor.GetDistanceToFloor();
			if (FMath::Abs(Target.Z - Agent.GetActorLocation().Z) > Settings.MaxProjectionHeight) return false;

			const FCollisionQueryParams Params(SCENE_QUERY_STAT(FOLDGridPlacement), false, &Agent);
			return !Agent.GetWorld()->OverlapBlockingTestByChannel(Target, FQuat::Identity,
				Body->GetCollisionObjectType(), FCollisionShape::MakeCapsule(Radius, HalfHeight), Params,
				FCollisionResponseParams(Body->GetCollisionResponseToChannels()));
		}

		int32 InitialSteps(double CellSize, const FVector& Start) const
		{
			// Alignment within the current cell is free. Escaping to a neighbor costs a step.
			return FVector::DistSquared2D(FOLDGrid::Center(Feet, CellSize), Start) > 1. ? 1 : 0;
		}

		bool FindStart(double CellSize, FVector& Start) const
		{
			if (Feet.ContainsNaN()) return false;
			// Recover a displaced pawn during a paid move. Entry placement runs only once.
			const FVector Center = FOLDGrid::Center(Feet, CellSize);
			if (Step(Feet, Center, Start)) return true;
			const FVector Directions[] = {FVector(1, 0, 0), FVector(0, 1, 0), FVector(-1, 0, 0), FVector(0, -1, 0)};
			double BestDistance = TNumericLimits<double>::Max();
			for (const FVector& Direction : Directions)
			{
				FVector Candidate;
				if (!Step(Feet, Center + Direction * CellSize, Candidate)) continue;
				const double Distance = FVector::DistSquared(Feet, Candidate);
				if (Distance < BestDistance)
				{
					Start = Candidate;
					BestDistance = Distance;
				}
			}
			return BestDistance < TNumericLimits<double>::Max();
		}
	};
}

float FOLDNavigation::ApproachTolerance(const FBox& Bounds, const FVector& Origin, float Range, float AgentRadius)
{
	// A nearby pawn may occupy the exact projected point. Leave room to stop on its perimeter.
	// Use only the remaining reach budget. Execution rechecks line of sight and distance.
	const float Distance = static_cast<float>(FVector::Dist(Origin, Bounds.GetClosestPointTo(Origin)));
	return FMath::Max(0.f, FMath::Min(AgentRadius, Range - Distance));
}

bool FOLDNavigation::FindApproach(const FBox& Bounds, const FVector& Feet, float Offset,
	TFunctionRef<bool(const FVector&, FVector&)> Probe, FVector& Out)
{
	if (!Bounds.IsValid || Feet.ContainsNaN() || !FMath::IsFinite(Offset) || Offset <= 0.f) return false;
	const FVector Near = Bounds.GetClosestPointTo(Feet);
	TArray<FVector, TInlineAllocator<8>> Candidates;
	auto AddSides = [&](const FVector& Point)
	{
		Candidates.AddUnique(FVector(Bounds.Min.X - Offset, Point.Y, Near.Z));
		Candidates.AddUnique(FVector(Bounds.Max.X + Offset, Point.Y, Near.Z));
		Candidates.AddUnique(FVector(Point.X, Bounds.Min.Y - Offset, Near.Z));
		Candidates.AddUnique(FVector(Point.X, Bounds.Max.Y + Offset, Near.Z));
	};
	AddSides(Near);
	Candidates.Sort([&Feet](const FVector& A, const FVector& B)
	{
		return FVector::DistSquared2D(Feet, A) < FVector::DistSquared2D(Feet, B);
	});
	auto TrySides = [&](int32 First)
	{
		for (int32 I = First; I < Candidates.Num(); ++I)
		{
			FVector Projected;
			if (!Probe(Candidates[I], Projected)) continue;
			Out = Projected;
			return true;
		}
		return false;
	};
	if (TrySides(0)) return true;
	// At an oblique angle the closest edge may touch the wall containing the door.
	// Keep the same reach and projection checks on a second sample inside each face.
	const int32 First = Candidates.Num();
	AddSides((Near + Bounds.GetCenter()) * 0.5);
	if (Candidates.Num() > First)
	{
		auto Extra = MakeArrayView(Candidates.GetData() + First, Candidates.Num() - First);
		Extra.Sort([&Feet](const FVector& A, const FVector& B)
		{
			return FVector::DistSquared2D(Feet, A) < FVector::DistSquared2D(Feet, B);
		});
	}
	return TrySides(First);
}

void UFOLDNavigationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (auto* Modes = Collection.InitializeDependency<UFOLDPlayModeSubsystem>())
	{
		Modes->BeforeModeChange().AddUObject(this, &UFOLDNavigationSubsystem::InvalidateRoutes);
	}
}

void UFOLDNavigationSubsystem::Deinitialize()
{
	if (auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>())
	{
		Modes->BeforeModeChange().RemoveAll(this);
	}
	InvalidateRoutes();
	Super::Deinitialize();
}

void UFOLDNavigationSubsystem::InvalidateRoutes()
{
	Reservations.Reset();
}

bool UFOLDNavigationSubsystem::IsInCombat() const
{
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	return Modes && Modes->IsInCombat();
}

bool UFOLDNavigationSubsystem::HasValidGrid() const
{
	return FMath::IsFinite(CellSize) && CellSize >= 10.f && MaxExpandedCells > 0;
}

bool UFOLDNavigationSubsystem::PlanCombatEntry(const TArray<APawn*>& Agents, FFOLDCombatPlacement& Out) const
{
	Out = {};
	if (Agents.IsEmpty() || !HasValidGrid()) return false;
	FFOLDCombatPlacement Plan;
	for (APawn* Agent : Agents)
	{
		auto* Controller = IsValid(Agent) ? Cast<AAIController>(Agent->GetController()) : nullptr;
		if (!IsValid(Controller) || Controller->GetPawn() != Agent || Agent->GetWorld() != GetWorld()) return false;
		const FFOLDAgentQuery Query(*Controller, Reservations);
		if (!Query.Data) return false;
		const FVector Start = Agent->GetActorLocation();
		auto Probe = [&](const FVector&, const FVector& Desired, FVector& Target)
		{
			if (!Query.PlacementTarget(Desired, Target)) return false;
			const FOLDGrid::FPlacementClaim Destination{Target, Query.Radius, Query.HalfHeight};
			return !Plan.Entries.ContainsByPredicate([&](const auto& Entry)
			{
				return Entry.Claim.Blocks(Start, Destination);
			});
		};
		FVector Destination;
		if (!FOLDGrid::FindNearestCenter(Query.Feet, CellSize, CombatPlacementRings, Probe, Destination)) return false;
		Plan.Entries.Add({Agent, Start, {Destination, Query.Radius, Query.HalfHeight}});
	}
	Out = MoveTemp(Plan);
	return true;
}

bool UFOLDNavigationSubsystem::ApplyCombatEntry(const FFOLDCombatPlacement& Plan) const
{
	if (Plan.IsEmpty()) return false;
	using FEntry = FFOLDCombatPlacement::FEntry;
	const auto& Entries = Plan.Entries;
	// Cancellation and overlap callbacks can invalidate a previously valid placement.
	int32 Applied = 0;
	for (const FEntry& Entry : Entries)
	{
		APawn* Agent = Entry.Agent.Get();
		if (!Agent || !Agent->GetActorLocation().Equals(Entry.Start)) break;
		auto* Controller = Cast<AAIController>(Agent->GetController());
		if (!IsValid(Controller) || Controller->GetPawn() != Agent || Agent->GetWorld() != GetWorld()) break;
		const FFOLDAgentQuery Query(*Controller, Reservations);
		const FVector& Destination = Entry.Claim.Location;
		FVector Desired = Destination;
		Desired.Z = Query.Feet.Z;
		FVector Target;
		if (!Query.PlacementTarget(Desired, Target) || !Target.Equals(Destination)) break;
		Agent->GetMovementComponent()->StopMovementImmediately();
		if (!Entry.Start.Equals(Destination)
			&& !Agent->SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics)) break;
		++Applied;
	}
	if (Applied == Entries.Num() && !Entries.ContainsByPredicate([](const FEntry& Entry)
	{
		return !Entry.Agent.IsValid() || !Entry.Agent->GetActorLocation().Equals(Entry.Claim.Location);
	})) return true;

	while (Applied > 0)
	{
		const auto& Entry = Entries[--Applied];
		if (auto* Agent = Entry.Agent.Get())
			Agent->SetActorLocation(Entry.Start, false, nullptr, ETeleportType::TeleportPhysics);
	}
	return false;
}

int32 UFOLDNavigationSubsystem::GetStepCost(const APawn& Agent) const
{
	const auto* Combat = Agent.FindComponentByClass<UFOLDCombatComponent>();
	return FMath::Clamp(GetNavigationSettings(Agent).ActionPointsPerStep, 1, 1000)
		+ (Combat ? Combat->MovementPenalty() : 0);
}

bool UFOLDNavigationSubsystem::FindCombatPath(APawn* Agent, FVector Destination, TArray<FVector>& OutPoints) const
{
	FFOLDMovePlan Plan;
	const bool bFound = PlanCombatMove(Agent, Destination, Plan);
	OutPoints = MoveTemp(Plan.Steps);
	return bFound;
}

bool UFOLDNavigationSubsystem::PlanCombatMove(APawn* Agent, FVector Destination, FFOLDMovePlan& OutPlan) const
{
	OutPlan = {};
	auto* Controller = IsValid(Agent) ? Cast<AAIController>(Agent->GetController()) : nullptr;
	if (!IsInCombat() || !Controller || Controller->GetPawn() != Agent) return false;
	FAIMoveRequest Request(Destination);
	return PrepareMove(*Controller, Request, 0.f, OutPlan);
}

bool UFOLDNavigationSubsystem::BeginArea(APawn& Agent, int32 MaxSteps, FOLDGrid::FReachableArea& Area) const
{
	auto* Controller = Cast<AAIController>(Agent.GetController());
	if (!Controller || Controller->GetPawn() != &Agent || Agent.GetWorld() != GetWorld()
		|| !IsInCombat() || !HasValidGrid()) return false;
	const FFOLDAgentQuery Query(*Controller, Reservations);
	FVector Start;
	if (!Query.FindStart(CellSize, Start)) return false;
	Area.Begin(Start, CellSize, Query.InitialSteps(CellSize, Start), MaxSteps, FMath::Min(MaxExpandedCells, 4096));
	return true;
}

bool UFOLDNavigationSubsystem::AdvanceArea(APawn& Agent, int32 Budget, FOLDGrid::FReachableArea& Area) const
{
	auto* Controller = Cast<AAIController>(Agent.GetController());
	if (!Controller || Controller->GetPawn() != &Agent || Agent.GetWorld() != GetWorld() || !IsInCombat()) return false;
	const FFOLDAgentQuery Query(*Controller, Reservations);
	Area.Advance(Budget, [&Query](const FVector& From, const FVector& Desired, FVector& Next)
	{
		return Query.Step(From, Desired, Next);
	});
	return true;
}

bool UFOLDNavigationSubsystem::FormationSlot(AAIController& Controller, const FVector& Origin,
	const FVector& Desired, FVector& Out, bool bCheckOccupants) const
{
	if (!IsValid(Controller.GetPawn()) || Controller.GetWorld() != GetWorld() || IsInCombat()) return false;
	const FFOLDAgentQuery Query(Controller, Reservations);
	return Query.Project(Desired, Query.Radius * .45f, Out)
		&& Query.ClearSegment(Origin, Out, true)
		&& (!bCheckOccupants || Query.ClearSegment(Out, Out));
}

bool UFOLDNavigationSubsystem::ReserveRoute(UObject& Owner, const FFOLDMovePlan& Plan)
{
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	return Modes && Modes->IsInCombat() && !Modes->IsApplyingMode() && Reservations.TryClaim(Owner, Plan.Steps);
}

bool UFOLDNavigationSubsystem::PrepareMove(AAIController& Controller, FAIMoveRequest& Request,
	float InteractionRange, FFOLDMovePlan& OutPlan) const
{
	if (IsInCombat())
	{
		FOLDGrid::FPathSearch Search;
		return AdvanceCombatPath(Controller, Request, InteractionRange, Search, MaxExpandedCells, OutPlan)
			== FOLDGrid::EPathStatus::Found;
	}

	OutPlan = {};
	if (!IsValid(Controller.GetPawn()) || Controller.GetWorld() != GetWorld() || !Request.IsValid()) return false;
	const bool bApproach = Request.IsMoveToActorRequest();
	AActor* Target = bApproach ? Request.GetGoalActor() : nullptr;
	if (bApproach && (!IsValid(Target) || Target->GetWorld() != GetWorld()
		|| !FMath::IsFinite(InteractionRange) || InteractionRange <= 0.f)) return false;

	const FFOLDAgentQuery Query(Controller, Reservations);
	if (!Query.Data || Query.Feet.ContainsNaN() || Request.GetDestination().ContainsNaN()) return false;
	const bool bTrackActor = bApproach && Target->IsA<APawn>();
	float Acceptance = bTrackActor ? FMath::Max(1.f, InteractionRange * 0.6f) : 1.f;
	if (!bTrackActor)
	{
		FVector Projected;
		if (bApproach)
		{
			// A station's pivot can be inside an obstacle. Check reach from the projected floor.
			const FVector AgentOffset = Query.Agent.GetActorLocation() - Query.Feet;
			auto Probe = [&](const FVector& Desired, FVector& Point)
			{
				return Query.Project(Desired, Query.Settings.ClickRadius, Point)
					&& FOLDInteraction::InReachFrom(&Query.Agent, Target, Point + AgentOffset, InteractionRange);
			};
			const float Offset = FMath::Max(Query.Radius, InteractionRange * 0.5f);
			const FBox Bounds = Target->GetComponentsBoundingBox(false);
			if (!FOLDNavigation::FindApproach(Bounds, Query.Feet, Offset, Probe, Projected)) return false;
			Acceptance = FOLDNavigation::ApproachTolerance(Bounds, Projected + AgentOffset, InteractionRange, Query.Radius);
			Request = FAIMoveRequest(Projected);
		}
		else
		{
			if (!Query.Project(Request.GetGoalLocation(), Query.Settings.ClickRadius, Projected)) return false;
			Request.UpdateGoalLocation(Projected);
		}
		Request.SetProjectGoalLocation(false);
		Request.SetRequireNavigableEndLocation(true);
	}
	Request.SetNavigationFilter(Query.Filter);
	Request.SetAllowPartialPath(false);
	Request.SetUsePathfinding(true);
	Request.SetCanStrafe(true);
	Request.SetReachTestIncludesAgentRadius(false);
	Request.SetAcceptanceRadius(Acceptance);
	return true;
}

FOLDGrid::EPathStatus UFOLDNavigationSubsystem::AdvanceCombatPath(AAIController& Controller,
	const FAIMoveRequest& Request, float InteractionRange, FOLDGrid::FPathSearch& Search, int32 Budget,
	FFOLDMovePlan& OutPlan) const
{
	using FOLDGrid::EPathStatus;
	OutPlan = {};
	if (!HasValidGrid() || !IsInCombat() || Controller.GetWorld() != GetWorld()
		|| !IsValid(Controller.GetPawn()) || !Request.IsValid()) return EPathStatus::Failed;
	const bool bApproach = Request.IsMoveToActorRequest();
	AActor* Target = bApproach ? Request.GetGoalActor() : nullptr;
	if (bApproach && (!IsValid(Target) || Target->GetWorld() != GetWorld()
		|| !FMath::IsFinite(InteractionRange) || InteractionRange <= 0.f)) return EPathStatus::Failed;
	const FFOLDAgentQuery Query(Controller, Reservations);
	FVector Start;
	if (!Query.FindStart(CellSize, Start)) return EPathStatus::Failed;
	FVector Goal = FVector::ZeroVector;
	if (!bApproach)
	{
		const FVector Desired = FOLDGrid::Center(Request.GetGoalLocation(), CellSize);
		if (!Query.Project(Desired, 1.f, Goal) || FVector::DistSquared2D(Desired, Goal) > 0.01
			|| Reservations.IsBlocked(Goal)) return EPathStatus::Failed;
	}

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
		if (!bApproach) return FOLDGrid::MinimumSteps(Point, Goal, CellSize);
		if (!TargetBounds.IsValid) return 0.;
		const FVector Origin = Point + AgentOffset;
		return FMath::Max(0., FOLDGrid::MinimumSteps(Origin, TargetBounds.GetClosestPointTo(Origin), CellSize)
			- InteractionRange / CellSize);
	};
	const EPathStatus Status = Search.Advance(Start, CellSize, FMath::Min(MaxExpandedCells, 4096), Budget,
		Step, IsGoal, Estimate, OutPlan.Steps);
	if (Status == EPathStatus::Found)
	{
		OutPlan.SetStepCosts(GetStepCost(Query.Agent), Query.InitialSteps(CellSize, Start) == 0);
	}
	return Status;
}

bool UFOLDNavigationSubsystem::CanTakeStep(AAIController& Controller, const FVector& Destination,
	const UObject& Owner) const
{
	if (!IsInCombat() || !IsValid(Controller.GetPawn()) || Controller.GetWorld() != GetWorld()) return false;
	if (!Reservations.Owns(Destination, Owner)) return false;
	const FFOLDAgentQuery Query(Controller, Reservations, &Owner);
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
