#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/SceneComponent.h"
#include "Misc/AutomationTest.h"
#include "Navigation/FOLDGridPath.h"
#include "Navigation/FOLDGridReservations.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "Travel/FOLDPartyArrival.h"
#include "Core/FOLDActorRefSubsystem.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Items/FOLDItem.h"
#include "Misc/ScopeExit.h"
#include "UObject/Script.h"
#include "World/FOLDWorldObjects.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDApproachTest, "FOLD.Navigation.Approach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDApproachTest::RunTest(const FString& Parameters)
{
	const FBox Gate(FVector(337.5, -150, 0), FVector(362.5, 150, 190));
	const FVector Goal(257.5, 44, 98);
	const FVector Stopped(263.557, 48.655, 98);
	const float Tolerance = FOLDNavigation::ApproachTolerance(Gate, Goal, 160.f, 40.f);
	TestTrue(TEXT("A neighbouring pawn blocks the last centimetres but the gate is in reach"),
		FVector::Dist2D(Goal, Stopped) < Tolerance && Tolerance <= 40.f);
	TestEqual(TEXT("Projection at the edge cannot expand interaction range"),
		FOLDNavigation::ApproachTolerance(Gate, FVector(180, 0, 98), 160.f, 40.f), 2.5f);
	TestEqual(TEXT("No spare range after vertical projection"),
		FOLDNavigation::ApproachTolerance(Gate, FVector(350, 0, 350), 160.f, 40.f), 0.f);

	const FBox Station(FVector(-30, -90, 0), FVector(30, 90, 120));
	const FVector Feet(-600, 40, 0);
	FVector Point = Feet;
	int32 Probes = 0;
	auto Probe = [&](const FVector& Desired, FVector& Out)
	{
		++Probes;
		Out = Desired + FVector(0, 0, 2);
		return Desired.Y > Station.Max.Y;
	};
	TestTrue(TEXT("Try another side when the facing side is blocked"),
		FOLDNavigation::FindApproach(Station, Feet, 80.f, Probe, Point));
	TestTrue(TEXT("Use projected floor outside the station"), Point == FVector(-30, 170, 2) && Probes == 2);
	Probes = 0;
	auto Blocked = [&](const FVector& Desired, FVector& Out)
	{
		if (++Probes == 1) TestTrue(TEXT("Nearest side first"), Desired == FVector(-110, 40, 0));
		Out = Desired;
		return false;
	};
	TestFalse(TEXT("No usable side"), FOLDNavigation::FindApproach(Station, Feet, 80.f, Blocked, Point));
	TestTrue(TEXT("Bounded search leaves the output intact"), Probes == 8 && Point == FVector(-30, 170, 2));
	auto ClearOfWall = [](const FVector& Desired, FVector& Out)
	{
		Out = Desired;
		return Desired.X < 300 && FMath::Abs(Desired.Y) < 100;
	};
	TestTrue(TEXT("Approach from the clinic past the wall jamb"),
		FOLDNavigation::FindApproach(Gate, FVector(-114,342,0), 80.f, ClearOfWall, Point)
		&& Point.Equals(FVector(257.5,75,0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDGridPathTest, "FOLD.Grid.ShortestPath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDGridPathTest::RunTest(const FString& Parameters)
{
	const FVector Start(50, 50, 0), Goal(250, 250, 0);
	TArray<FVector> Path;
	TSet<FVector> Blocked;
	const auto Step = [&](const FVector&, const FVector& Desired, FVector& Next)
	{
		Next = Desired;
		return Desired.X >= 0. && Desired.Y >= 0. && Desired.X < 300. && Desired.Y < 300.
			&& !Blocked.Contains(Desired);
	};
	const auto IsGoal = [&](const FVector& Point) { return Point == Goal; };
	const auto Estimate = [&](const FVector& Point) { return FOLDGrid::MinimumSteps(Point, Goal, 100.); };
	TestTrue(TEXT("Diagonal route"), FOLDGrid::FindPath(Start, 100., 32, Step, IsGoal, Estimate, Path));
	TestTrue(TEXT("Shortest route crosses center"), Path == TArray<FVector>{Start, FVector(150, 150, 0), Goal});
	Blocked.Add(FVector(150, 50, 0));
	TestTrue(TEXT("Find detour"), FOLDGrid::FindPath(Start, 100., 32, Step, IsGoal, Estimate, Path));
	TestTrue(TEXT("Do not cut a blocked corner"), Path.Num() == 4 && Path[1] == FVector(50, 150, 0));
	Blocked.Add(FVector(50, 150, 0));
	TestFalse(TEXT("No exits"), FOLDGrid::FindPath(Start, 100., 32, Step, IsGoal, Estimate, Path));
	TestTrue(TEXT("No stale path"), Path.IsEmpty());
	Blocked.Reset();
	TestFalse(TEXT("Search budget"), FOLDGrid::FindPath(Start, 100., 1, Step, IsGoal, Estimate, Path));
	TestTrue(TEXT("No partial result"), Path.IsEmpty());
	TestTrue(TEXT("Already there"), FOLDGrid::FindPath(Goal, 100., 1, Step, IsGoal, Estimate, Path) && Path.Num() == 1);
	TestFalse(TEXT("Invalid size"), FOLDGrid::FindPath(Start, 0., 32, Step, IsGoal, Estimate, Path));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDGridPlacementTest, "FOLD.Grid.CombatPlacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDGridPlacementTest::RunTest(const FString& Parameters)
{
	const FVector Feet(98, 97, 8);
	TSet<FVector> Blocked;
	int32 Probes = 0;
	auto Probe = [&](const FVector& From, const FVector& Desired, FVector& Result)
	{
		++Probes;
		if (Blocked.Contains(Desired)) return false;
		Result = FVector(Desired.X, Desired.Y, From.Z + 3.);
		return true;
	};
	FVector Point;
	TestTrue(TEXT("Free center uses projected floor"), FOLDGrid::FindNearestCenter(Feet, 100., 2, Probe, Point)
		&& Point == FVector(50, 50, 11));
	TestEqual(TEXT("One probe for a free center"), Probes, 1);
	Blocked.Add(FVector(50, 50, 8));
	Blocked.Add(FVector(150, 50, 8));
	Blocked.Add(FVector(50, 150, 8));
	TestTrue(TEXT("Near diagonal wins over a farther cardinal"), FOLDGrid::FindNearestCenter(Feet, 100., 2, Probe, Point)
		&& Point == FVector(150, 150, 11));
	TestTrue(TEXT("Prefer own cell at a boundary"), FOLDGrid::FindNearestCenter(FVector(0, -100, 8), 100., 1, Probe, Point)
		&& Point == FVector(50, -50, 11));

	auto Sparse = [](const FVector&, const FVector& Desired, FVector& Result)
	{
		Result = Desired;
		return Desired.X == 250. || (Desired.X == -50. && Desired.Y == -50.);
	};
	TestTrue(TEXT("Second ring can be closer than first"), FOLDGrid::FindNearestCenter(Feet, 100., 2, Sparse, Point)
		&& Point == FVector(250, 50, 8));
	TestTrue(TEXT("Respect ring limit"), FOLDGrid::FindNearestCenter(Feet, 100., 1, Sparse, Point)
		&& Point == FVector(-50, -50, 8));
	TestFalse(TEXT("No valid placement"), FOLDGrid::FindNearestCenter(Feet, 100., 0, Sparse, Point));
	TestTrue(TEXT("Failed probes do not publish a destination"), Point == FVector(-50, -50, 8));
	TestFalse(TEXT("Reject invalid grid"), FOLDGrid::FindNearestCenter(Feet, 0., 2, Probe, Point));

	const FOLDGrid::FPlacementClaim Claim{FVector(50, 50, 90), 40.f, 90.f};
	const FVector Start(-50, 50, 90);
	TestTrue(TEXT("Cannot share a destination"), Claim.Blocks(Start, Claim));
	TestTrue(TEXT("Cannot cross a claimed center"), Claim.Blocks(Start, {FVector(150, 50, 90), 40.f, 90.f}));
	TestFalse(TEXT("Adjacent cells are free"), Claim.Blocks(Start, {Start, 40.f, 90.f}));
	TestFalse(TEXT("Separate floors"), Claim.Blocks(FVector(50, 50, 390), {FVector(50, 50, 390), 40.f, 90.f}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDGridFloorsTest, "FOLD.Grid.Floors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDGridFloorsTest::RunTest(const FString& Parameters)
{
	const FVector Origin(-50, 50, 0);
	TestTrue(TEXT("Negative XY and unsnapped height"), FOLDGrid::Center(FVector(-1, 0, 7), 100.) == FVector(-50, 50, 7));
	TestFalse(TEXT("Reject a floor below the click"), FOLDGrid::AcceptProjection(FVector(-50, 50, 300), Origin, 40., 50.));
	TestFalse(TEXT("Projection has a radial bound"), FOLDGrid::AcceptProjection(Origin, FVector(-20, 80, 0), 40., 50.));
	TestTrue(TEXT("Small elevation change"), FOLDGrid::AcceptProjection(Origin, FVector(-50, 50, 20), 40., 50.));

	// A ramp returns above the starting cell. XY alone cannot identify the destination.
	const TArray<FVector> Ramp{Origin, FVector(50, 50, 30), FVector(50, 150, 60),
		FVector(-50, 150, 90), FVector(-50, 50, 120)};
	const auto Step = [&](const FVector& From, const FVector& Desired, FVector& Next)
	{
		const int32 Index = Ramp.IndexOfByKey(From);
		if (Index == INDEX_NONE || !Ramp.IsValidIndex(Index + 1)) return false;
		Next = Ramp[Index + 1];
		return Desired.X == Next.X && Desired.Y == Next.Y;
	};
	TArray<FVector> Path;
	const auto Done = [&](const FVector& Point) { return Point == Ramp.Last(); };
	TestTrue(TEXT("Reach upper floor"), FOLDGrid::FindPath(Origin, 100., 8, Step, Done,
		[](const FVector&) { return 0.; }, Path));
	TestTrue(TEXT("Separate nodes at same XY"), Path == Ramp);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDGridAreaTest, "FOLD.Grid.ReachableArea",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDGridAreaTest::RunTest(const FString& Parameters)
{
	const FVector Start(-50, 50, 0);
	const FVector Goal(150, 150, 0);
	const FVector Wall(50, 50, 0);
	const auto Step = [&](const FVector&, const FVector& Desired, FVector& Next)
	{
		Next = Desired;
		return Next != Wall;
	};
	const auto IsGoal = [&](const FVector& Point) { return Point == Goal; };
	const auto Estimate = [&](const FVector& Point) { return FOLDGrid::MinimumSteps(Point, Goal, 100.); };
	FOLDGrid::FReachableArea Area;
	Area.Begin(Start, 100., 0, 3, 100);
	Area.Advance(1, Step);
	TestFalse(TEXT("Yield between rings"), Area.IsComplete());
	TestEqual(TEXT("One obstacle excludes two diagonals and one exit"), Area.GetCells().Num(), 6);
	Area.Advance(100, Step);
	TestTrue(TEXT("Finish within the radius"), Area.IsComplete());
	bool bFound = false;
	for (const auto& Cell : Area.GetCells())
	{
		TestTrue(TEXT("Never cross the wall or exceed the budget"), Cell.Point != Wall && Cell.Steps <= 3);
		if (Cell.Point == Goal) bFound = Cell.Steps == 3;
	}
	TestTrue(TEXT("Reach by a three-step detour"), bFound);

	FOLDGrid::FPathSearch Search;
	TArray<FVector> Path;
	TestTrue(TEXT("Hover path yields"), Search.Advance(Start, 100., 100, 1, Step, IsGoal, Estimate, Path)
		== FOLDGrid::EPathStatus::Searching);
	TestTrue(TEXT("No incomplete hover route"), Path.IsEmpty());
	TestTrue(TEXT("Resume same path"), Search.Advance(Start, 100., 100, 100, Step, IsGoal, Estimate, Path)
		== FOLDGrid::EPathStatus::Found);
	TArray<FVector> Command;
	TestTrue(TEXT("Full command"), FOLDGrid::FindPath(Start, 100., 100, Step, IsGoal, Estimate, Command));
	TestTrue(TEXT("Same route and cost"), Path == Command && Path.Num() == 4);

	Area.Begin(Start, 100., 1, 0, 100);
	TestTrue(TEXT("No free move to a neighboring start"), Area.GetCells().IsEmpty());
	Area.Begin(Start, 100., 0, 0, 100);
	Area.Advance(1, Step);
	TestEqual(TEXT("Free alignment only"), Area.GetCells().Num(), 1);
	Area.Begin(Start, 100., 0, 4, 3);
	Area.Advance(100, Step);
	TestEqual(TEXT("Cell cap"), Area.GetCells().Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDGridReservationsTest, "FOLD.Grid.Reservations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDGridReservationsTest::RunTest(const FString& Parameters)
{
	FOLDGrid::FReservations Claims;
	auto* First = NewObject<USceneComponent>();
	auto* Second = NewObject<USceneComponent>();
	const FVector A(-50, 50, 0), B(50, 50, 0), C(150, 50, 0), Upper(50, 50, 300);
	TestTrue(TEXT("Reserve entire first route"), Claims.TryClaim(*First, {A, B}));
	const uint32 Revision = Claims.GetRevision();
	TestTrue(TEXT("Route belongs to its command"), Claims.Owns(A, *First));
	TestFalse(TEXT("Owner may traverse"), Claims.IsBlocked(B, First));
	TestTrue(TEXT("Other request must detour"), Claims.IsBlocked(B, Second));
	TestFalse(TEXT("Reject conflicts atomically"), Claims.TryClaim(*Second, {C, B}));
	TestFalse(TEXT("No partial claims"), Claims.IsBlocked(C));
	TestEqual(TEXT("No invalidation on rejection"), Claims.GetRevision(), Revision);
	TestTrue(TEXT("A different floor remains usable"), Claims.TryClaim(*Second, {Upper}));
	Claims.Release(*First);
	TestFalse(TEXT("Cancellation frees first route"), Claims.IsBlocked(A) || Claims.IsBlocked(B));
	TestTrue(TEXT("Claim on another floor survives"), Claims.IsBlocked(Upper));
	TestTrue(TEXT("Can reuse after cancellation"), Claims.TryClaim(*Second, {B, C}));
	Claims.Release(*First);
	TestTrue(TEXT("Stale cleanup cannot release a replacement"), Claims.IsBlocked(B));
	Claims.Release(*Second);
	TestFalse(TEXT("No remaining claims"), Claims.IsBlocked(B) || Claims.IsBlocked(C) || Claims.IsBlocked(Upper));
	TestTrue(TEXT("Reserve again before mode change"), Claims.TryClaim(*First, {A, B}));
	Claims.Reset();
	TestFalse(TEXT("Previous mode cannot continue walking"), Claims.Owns(A, *First) || Claims.IsBlocked(B));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDNavAssetsTest, "FOLD.Navigation.ArrivalAndStation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDNavAssetsTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Station world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};
	auto* Arrival = World->SpawnActor<AFOLDPartyArrival>();
	auto* Roles = World->GetSubsystem<UFOLDActorRefSubsystem>();
	if (!TestNotNull(TEXT("Party arrival"), Arrival) || !TestNotNull(TEXT("Arrival registry"), Roles)) return false;
	Arrival->ConfigureEntrance(FOLDTags::Arrival);
	TestNotNull(TEXT("Entrance has a transform"), Arrival->GetRootComponent());
	if (!TestNotNull(TEXT("Arrival identity"), Arrival->IDComponent.Get())) return false;
	TestTrue(TEXT("Register the authored arrival role"), Roles->RegisterActor(*Arrival->IDComponent));
	TestTrue(TEXT("Travel resolves the party entrance"), Roles->GetActorByTag(FOLDTags::Arrival) == Arrival);
	Arrival->Destroy();
	TestNull(TEXT("Destroyed entrance cannot receive travellers"), Roles->GetActorByTag(FOLDTags::Arrival));

	// The playable crate is a station. It must not advertise a fallback Use when empty.
	auto* Station = World->SpawnActor<AFOLDStation>();
	if (!TestNotNull(TEXT("Station"), Station)) return false;
	FFOLDInteractionQuery Query;
	Query.Interactor = World->SpawnActor<AActor>();
	Query.Hit = FHitResult(Station, nullptr, Station->GetActorLocation(), FVector::UpVector);
	Query.Hit.bBlockingHit = true;
	const auto Gather = [&]
	{
		// This transient world has not begun play. Enable ProcessEvent only for the interface call.
		FEditorScriptExecutionGuard ScriptGuard;
		return IFOLDInteractionTarget::Execute_GatherInteractionOptions(Station, Query);
	};
	TestTrue(TEXT("Empty crate"), Gather().IsEmpty());
	Station->Goods.Add({NewObject<UFOLDItemDefinition>(), 1});
	const auto Options = Gather();
	TestTrue(TEXT("Single live loot operation"), Options.Num() == 1 && Options[0].Action == FOLDTags::Loot
		&& !Options[0].Label.IsEmptyOrWhitespace() && Options[0].Ability == UFOLDWorldInteraction::StaticClass());
	Station->Goods.Reset();
	TestTrue(TEXT("No stale crate action"), Gather().IsEmpty());
	return true;
}
#endif
