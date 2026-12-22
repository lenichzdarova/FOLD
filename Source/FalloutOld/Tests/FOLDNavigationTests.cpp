#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Navigation/FOLDGridPath.h"
#include "Navigation/GridActor.h"
#include "Navigation/NavTargetActor.h"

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
	const auto Estimate = [&](const FVector& Point) { return FVector::Dist(Point, Goal); };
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDNavAssetsTest, "FOLD.Navigation.BlueprintParents",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDNavAssetsTest::RunTest(const FString& Parameters)
{
	const UClass* Grid = LoadClass<AActor>(nullptr, TEXT("/Game/Blueprints/BP_GridActor.BP_GridActor_C"));
	const UClass* Container = LoadClass<AActor>(nullptr, TEXT("/Game/Blueprints/BP_container.BP_container_C"));
	TestTrue(TEXT("Grid actor redirect"), Grid && Grid->IsChildOf(AGridActor::StaticClass()));
	TestTrue(TEXT("Container interface"), Container && Container->ImplementsInterface(UNavTargetActor::StaticClass()));
	return true;
}
#endif
