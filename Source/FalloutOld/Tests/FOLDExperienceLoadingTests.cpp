#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDGameData.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtrTemplates.h"

namespace
{
	UFOLDGameData* MakeStreamingData()
	{
		auto* Data = NewObject<UFOLDGameData>();
		auto* Experience = NewObject<UFOLDExperienceDefinition>(Data);
		Experience->RequiredAssets.Emplace(FSoftObjectPath(TEXT("/Game/Data/Input/IA_CursorAction.IA_CursorAction")));
		Data->DefaultExperience = Experience;
		Data->NewGameMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/TestVillageEntrance.TestVillageEntrance")));
		return Data;
	}

	class FWaitForExperience final : public IAutomationLatentCommand
	{
	public:
		FWaitForExperience(FAutomationTestBase& InTest, UFOLDExperienceManagerComponent* InManager)
			: Test(InTest), Manager(InManager) {}

		virtual bool Update() override
		{
			if (Manager->GetState() == EFOLDExperienceState::LoadingAssets && FPlatformTime::Seconds() < Deadline)
				return false;

			const auto* Scenario = Manager->GetExperience();
			Test.TestTrue(TEXT("Dependency loaded before configuration"),
				Manager->GetState() == EFOLDExperienceState::Loaded && Scenario
				&& Scenario->RequiredAssets.Num() == 1 && Scenario->RequiredAssets[0].IsValid());
			Test.TestFalse(TEXT("Loading alone never announces Ready"), Manager->IsReady());
			return true;
		}

	private:
		FAutomationTestBase& Test;
		TStrongObjectPtr<UFOLDExperienceManagerComponent> Manager;
		double Deadline = FPlatformTime::Seconds() + 30.0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDExperienceStreamingTest, "FOLD.Experience.Streaming",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDExperienceStreamingTest::RunTest(const FString& Parameters)
{
	auto* Manager = NewObject<UFOLDExperienceManagerComponent>();
	Manager->StartLoading(TSoftObjectPtr<UFOLDGameData>(MakeStreamingData()), NAME_None, FString(), {});
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForExperience(*this, Manager));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDExperienceCancellationTest, "FOLD.Experience.Cancellation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDExperienceCancellationTest::RunTest(const FString& Parameters)
{
	auto* Manager = NewObject<UFOLDExperienceManagerComponent>();
	int32 Calls = 0;
	int32 Aborts = 0;
	Manager->StartLoading(TSoftObjectPtr<UFOLDGameData>(MakeStreamingData()), NAME_None, FString(),
		FSimpleDelegate::CreateLambda([&Calls]() { ++Calls; }),
		FSimpleDelegate::CreateLambda([&Aborts]() { ++Aborts; }));
	const int32 BeforeStop = Calls; // An already resident asset may have completed inline.
	Manager->Stop();
	Manager->Stop();
	TestEqual(TEXT("Only unfinished requests are aborted once"), Aborts, 1 - BeforeStop);
	Manager->OnAssetsLoaded();
	Manager->OnFeatureActivated(true);
	Manager->OnLoadCancelled();
	TestEqual(TEXT("No callbacks after cancellation"), Calls, BeforeStop);
	TestTrue(TEXT("Shutdown releases stream and data"), Manager->GetState() == EFOLDExperienceState::Stopped
		&& !Manager->Stream && !Manager->GetGameData() && !Manager->GetExperience());
	TestFalse(TEXT("A stopped world cannot become playable"), Manager->CompleteStartup());

	auto* Failed = NewObject<UFOLDExperienceManagerComponent>();
	auto* Data = NewObject<UFOLDGameData>();
	auto* Scenario = NewObject<UFOLDExperienceDefinition>(Data);
	Scenario->GameFeaturesToEnable.Add(TEXT("FOLD_Unknown_Automation_Feature"));
	Data->DefaultExperience = Scenario;
	Data->NewGameMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/TestVillageEntrance.TestVillageEntrance")));
	int32 Errors = 0;
	Failed->StartLoading(TSoftObjectPtr<UFOLDGameData>(Data), NAME_None, FString(),
		FSimpleDelegate::CreateLambda([&Errors]() { ++Errors; }));
	TestEqual(TEXT("One failure callback"), Errors, 1);
	TestTrue(TEXT("Missing plugin prevents world preparation"),
		Failed->GetState() == EFOLDExperienceState::Failed && Failed->GetFailureReason().Contains(TEXT("FOLD_Unknown")));
	return true;
}

#endif
