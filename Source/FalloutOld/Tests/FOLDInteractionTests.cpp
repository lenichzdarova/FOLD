#include "Mechanics/Interaction/FOLDInteraction.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityInteract.h"
#include "Core/FOLDGameplayTags.h"
#include "Mechanics/Interaction/FOLDInteractionAbilities.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDInteractionOrderTest, "FOLD.Interaction.ChoiceOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDInteractionOrderTest::RunTest(const FString& Parameters)
{
	FFOLDInteractionOption Inspect;
	Inspect.Action = FOLDTags::Inspect;
	Inspect.Ability = UFOLDInspectInteraction::StaticClass();
	FFOLDInteractionOption Open;
	Open.Action = FOLDTags::OpenDoor;
	Open.Ability = UFOLDDoorInteraction::StaticClass();
	Open.Executor = EFOLDInteractionExecutor::Target;
	Open.Priority = 100;
	auto Duplicate = Open;
	Duplicate.Priority = 10;
	TArray<FFOLDInteractionOption> Options{Inspect, Duplicate, Open};
	FOLDInteraction::SortAndDeduplicate(Options);
	if (!TestEqual(TEXT("One entry per tag"), Options.Num(), 2)) return false;
	TestEqual(TEXT("Default uses highest priority"), Options[0].Priority, 100);
	TestTrue(TEXT("Secondary action preserved"), Options[1].Matches(Inspect));

	auto Changed = Open;
	Changed.Action = FOLDTags::CloseDoor;
	TestFalse(TEXT("Stale Open must not become Close"), Changed.Matches(Open));
	Changed = Open;
	Changed.Executor = EFOLDInteractionExecutor::Interactor;
	TestFalse(TEXT("Cannot silently switch executor"), Changed.Matches(Open));
	Changed = Open;
	Changed.Ability = UFOLDUseInteraction::StaticClass();
	TestFalse(TEXT("Cannot silently switch ability"), Changed.Matches(Open));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDInteractionRulesTest, "FOLD.Interaction.Availability",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDInteractionRulesTest::RunTest(const FString& Parameters)
{
	FFOLDInteractionOption Option;
	Option.Action = FOLDTags::Use;
	Option.Label = FText::FromString(TEXT("Use"));
	Option.Ability = UFOLDUseInteraction::StaticClass();
	Option.RequiredTags.AddTag(FOLDTags::Player);
	Option.BlockedTags.AddTag(FOLDTags::Interact);
	FGameplayTagContainer Tags;
	TestFalse(TEXT("Requires player"), Option.Allows(Tags));
	Tags.AddTag(FOLDTags::Player);
	TestTrue(TEXT("Valid option"), Option.Allows(Tags));
	Tags.AddTag(FOLDTags::Interact);
	TestFalse(TEXT("Blocked tag wins"), Option.Allows(Tags));
	Tags.RemoveTag(FOLDTags::Interact);
	Option.Ability = UFOLDGameplayAbilityInteract::StaticClass();
	TestFalse(TEXT("No recursive command"), Option.Allows(Tags));
	Option.Ability = UFOLDUseInteraction::StaticClass();
	Option.Range = 0.f;
	TestFalse(TEXT("Range must be positive"), Option.Allows(Tags));
	const FFOLDInteractionQuery Missing;
	TestTrue(TEXT("Missing target"), FOLDInteraction::Gather(Missing).IsEmpty());
	TestFalse(TEXT("Missing target out of reach"), FOLDInteraction::InReach(Missing, 100.f));
	TestFalse(TEXT("Missing target cannot execute"), FOLDInteraction::Execute(Missing, Option));
	return true;
}
#endif
