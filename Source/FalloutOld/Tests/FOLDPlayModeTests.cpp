#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/SceneComponent.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "PlayerController/InputConfig.h"
#include "PlayerController/PlayerControllerConfig.h"
#include "PlayerController/FOLDPlayerView.h"
#include "Misc/ScopeExit.h"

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
	const TArray<FKey> Keys{ EKeys::F1,EKeys::F2,EKeys::F3,EKeys::F4,EKeys::F5,EKeys::F6 };
	TestTrue(TEXT("Party keys follow portrait order"), Defaults->PortraitKeys == Keys);
	TestTrue(TEXT("Toggle is separate from row keys"), Defaults->ToggleLinksKey == EKeys::G);
	TestNotNull(TEXT("Default toggle action"), Defaults->FindAction(FOLDTags::InputToggleCombat));
	const auto* Controller = LoadObject<UPlayerControllerConfig>(nullptr,
		TEXT("/Game/Data/DA_ControllerConfig.DA_ControllerConfig"));
	if (!TestNotNull(TEXT("Default controller"), Controller)) return false;
	TestTrue(TEXT("Controller references default actions"), Controller->IsUsable() && Controller->InputConfig == Defaults);
	for (FGameplayTag Icon : {FOLDTags::DefaultCursor.GetTag(), FOLDTags::Talk.GetTag(), FOLDTags::PickUp.GetTag(),
		FOLDTags::Loot.GetTag(), FOLDTags::OpenDoor.GetTag(), FOLDTags::Inspect.GetTag(), FOLDTags::Use.GetTag()})
	{
		TestNotNull(*FString::Printf(TEXT("Default cursor for %s"), *Icon.ToString()), Controller->CursorIcons.FindRef(Icon).Get());
	}
	TestTrue(TEXT("Talking has a distinct cursor"),
		Controller->CursorIcons.FindRef(FOLDTags::Talk) != Controller->CursorIcons.FindRef(FOLDTags::DefaultCursor));

	auto* Config = NewObject<UInputConfig>();
	TestNull(TEXT("Empty config has no binding"), Config->FindAction(FOLDTags::InputToggleCombat));
	Config->InputMappingContext = Defaults->InputMappingContext;
	TestNull(TEXT("Mapping alone does not bind combat by name"), Config->FindAction(FOLDTags::InputToggleCombat));
	auto* Custom = NewObject<UInputAction>();
	Config->InputActions.Add(FOLDTags::InputToggleCombat, Custom);
	TestTrue(TEXT("Explicit tag wins"), Config->FindAction(FOLDTags::InputToggleCombat) == Custom);
	Config->InputActions.FindChecked(FOLDTags::InputToggleCombat) = nullptr;
	TestNull(TEXT("Explicit None disables binding"), Config->FindAction(FOLDTags::InputToggleCombat));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPlayerCameraTest, "FOLD.Camera.Motion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPlayerCameraTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* Camera = World->SpawnActor<AFOLDPlayerView>();
	if (!TestNotNull(TEXT("Local camera"), Camera)) return false;
	Camera->SetPanSpeed(1500.f);
	for (int32 Frames : {30, 60, 120})
	{
		Camera->SetActorLocation(FVector::ZeroVector);
		for (int32 Index = 0; Index < Frames; ++Index) Camera->Pan(FVector2D(1., 0.), 1.f / Frames);
		TestTrue(TEXT("Constant distance per second"), Camera->GetActorLocation().Equals(FVector(1500., 0., 0.), .01));
	}
	Camera->SetActorLocation(FVector::ZeroVector);
	Camera->Pan(FVector2D(1., 1.), 1.f);
	TestTrue(TEXT("Diagonal speed capped"), FMath::IsNearlyEqual(Camera->GetActorLocation().Size(), 1500., .01));
	const FVector Origin = Camera->GetActorLocation();
	Camera->Pan(FVector2D(1., 0.), -1.f);
	Camera->Pan(FVector2D(0., .5), 1.f);
	TestTrue(TEXT("Analog magnitude retained"), Camera->GetActorLocation().Equals(Origin + FVector(0., 750., 0.), .01));
	Camera->Turn(1.f);
	Camera->Tick(.25f);
	Camera->Turn(-1.f);
	Camera->Tick(.25f);
	TestTrue(TEXT("One quarter turn"), Camera->GetActorRotation().Equals(FRotator(0., -90., 0.), .01));
	TestFalse(TEXT("No idle camera tick"), Camera->IsActorTickEnabled());
	return true;
}
#endif
