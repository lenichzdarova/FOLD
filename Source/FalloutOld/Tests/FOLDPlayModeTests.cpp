#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/SceneComponent.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "PlayerController/InputConfig.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPlayModeTransitions, "FOLD.PlayMode.Transitions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPlayModeTransitions::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>();
	auto* Navigation = World->GetSubsystem<UFOLDNavigationSubsystem>();
	if (!TestNotNull(TEXT("Mode subsystem"), Modes) || !TestNotNull(TEXT("Navigation"), Navigation))
	{
		World->DestroyWorld(false);
		return false;
	}

	int32 CancelCount = 0;
	int32 ApplyCount = 0;
	const auto Before = Modes->BeforeModeChange().AddLambda([&]()
	{
		TestTrue(TEXT("Previous mode visible during cancellation"), Modes->IsInCombat() == (CancelCount == 1));
		TestTrue(TEXT("Commands paused during cancellation"), Modes->IsApplyingMode());
		++CancelCount;
	});
	const auto Apply = Modes->ApplyModeTag().AddLambda([&](FGameplayTag ModeTag)
	{
		++ApplyCount;
		TestEqual(TEXT("One cancellation before each tag update"), CancelCount, ApplyCount);
		TestTrue(TEXT("New mode visible to navigation"), Navigation->IsInCombat() == (ApplyCount == 1));
		TestTrue(TEXT("Tag matches new mode"), Modes->GetModeTag() == ModeTag);
		TestFalse(TEXT("Reject a recursive toggle"), Modes->ToggleCombatMode());
	});

	FFOLDMovePlan Route;
	Route.Steps.Add(FVector(50, 50, 0));
	auto* Owner = NewObject<USceneComponent>();
	auto* Other = NewObject<USceneComponent>();
	TestFalse(TEXT("No reservations during exploration"), Navigation->ReserveRoute(*Owner, Route));
	TestTrue(TEXT("Initial exploration"), Modes->GetModeTag() == FOLDTags::ModeExploration);
	TestFalse(TEXT("No-op"), Modes->SetMode(EFOLDPlayMode::Exploration));
	TestFalse(TEXT("Reject invalid enum"), Modes->SetMode(static_cast<EFOLDPlayMode>(255)));
	FFOLDCombatPlacement Placement;
	TestFalse(TEXT("Reject a stale or empty encounter plan"), Modes->EnterCombat(Placement));
	TestEqual(TEXT("Rejected placement keeps exploration commands"), CancelCount, 0);
	TestTrue(TEXT("Enter without an opponent"), Modes->ToggleCombatMode());
	TestTrue(TEXT("Combat tag"), Modes->GetModeTag() == FOLDTags::ModeCombat);
	TestTrue(TEXT("Combat route"), Navigation->ReserveRoute(*Owner, Route));
	TestFalse(TEXT("Do not restart combat"), Modes->SetMode(EFOLDPlayMode::Combat));
	TestFalse(TEXT("No-op preserves claims"), Navigation->ReserveRoute(*Other, Route));
	const uint32 Revision = Navigation->GetReservationRevision();
	TestTrue(TEXT("Leave combat"), Modes->ToggleCombatMode());
	TestTrue(TEXT("Leaving invalidates routes"), Navigation->GetReservationRevision() != Revision);
	TestTrue(TEXT("Return to exploration"), Modes->GetModeTag() == FOLDTags::ModeExploration);
	TestFalse(TEXT("Commands resumed"), Modes->IsApplyingMode());
	TestEqual(TEXT("Exactly two changes"), ApplyCount, 2);
	TestEqual(TEXT("No extra cancellation"), CancelCount, 2);
	Modes->ApplyModeTag().Remove(Apply);
	Modes->BeforeModeChange().Remove(Before);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPlayModeInput, "FOLD.PlayMode.Input",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPlayModeInput::RunTest(const FString& Parameters)
{
	const auto* Defaults = LoadObject<UInputConfig>(nullptr,
		TEXT("/Game/Data/Input/DA_DefaultInputConfig.DA_DefaultInputConfig"));
	if (!TestNotNull(TEXT("Default input config"), Defaults)) return false;
	TestNotNull(TEXT("Default toggle action"), Defaults->FindToggleCombatAction());

	auto* Config = NewObject<UInputConfig>();
	TestNull(TEXT("Empty config has no binding"), Config->FindToggleCombatAction());
	Config->InputMappingContext = Defaults->InputMappingContext;
	auto* Custom = NewObject<UInputAction>();
	Config->InputActions.Add(FOLDTags::InputToggleCombat, Custom);
	TestTrue(TEXT("Explicit tag wins"), Config->FindToggleCombatAction() == Custom);
	Config->InputActions.FindChecked(FOLDTags::InputToggleCombat) = nullptr;
	TestNull(TEXT("Explicit None disables fallback"), Config->FindToggleCombatAction());
	return true;
}
#endif
