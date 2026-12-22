#include "PathBuilder.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDGridPathTest, "FOLD.Grid.ShortestPath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDGridPathTest::RunTest(const FString& Parameters)
{
	FNavGraph Graph(FVector(100, 100, 0), FVector(100, 100, 0), 10.f);
	const FVector A(5,5,0), B(15,5,0), C(5,25,0), D(5,35,0), End(35,35,0);
	Graph.Graph.Add(A).edges = {B, C};
	Graph.Graph.Add(B).edges = {D};
	Graph.Graph.Add(C).edges = {D};
	Graph.Graph.Add(D).edges = {End};
	Graph.Graph.Add(End);
	const FNavPathQuery Query(A, End);
	const auto Result = PathBuilder(&Graph, Query).GetPath();
	TestTrue(TEXT("Relax a previously discovered vertex"), Result.PathPoints == TArray<FVector>{A,C,D,End});
	Graph.Graph.FindChecked(D).bIsEmpty = false;
	TestFalse(TEXT("Blocked route"), PathBuilder(&Graph, Query).Success());
	TestTrue(TEXT("Already there"), PathBuilder(&Graph, FNavPathQuery(A,A)).Success());
	TestFalse(TEXT("Missing graph"), PathBuilder(nullptr, Query).Success());
	return true;
}
#endif
