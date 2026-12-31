#include "Mechanics/Interaction/FOLDInteraction.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "AbilitySystemComponent.h"
#include "Actions/FOLDTreatment.h"
#include "Character/FOLDCharacterInstance.h"
#include "SaveGame/FOLDSaveGame.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Actions/FOLDActionComponent.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityInteract.h"
#include "Core/FOLDGameplayTags.h"
#include "GameplayAbilities/Abilities/FOLDInteractionAbilities.h"
#include "Misc/AutomationTest.h"
#include "GameFramework/Actor.h"
#include "Rules/FOLDRuleScope.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDTreatmentLimitsTest, "FOLD.Interaction.Treatment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDTreatmentLimitsTest::RunTest(const FString& Parameters)
{
	const auto* Rule = GetDefault<UFOLDTargetSettings>()->Skills.FindByPredicate([](const FFOLDTargetRule& Skill)
	{
		return Skill.Operation == EFOLDTargetOperation::Surgery;
	});
	if (!TestTrue(TEXT("Treatment data"), Rule && Rule->Limit > 0 && Rule->Interval > Rule->Minutes)) return false;
	auto* Save = NewObject<UFOLDSaveGame>();
	Save->Version = UFOLDSaveGame::CurrentVersion;
	const FGuid Patient = FGuid::NewGuid();
	auto& Window = Save->Characters.FindOrAdd(Patient).Resources.Treatment.FindOrAdd(Rule->Action);
	for (int32 I=0; I<Rule->Limit; ++I)
		TestTrue(TEXT("Within window"), Window.Record(50+I, Rule->Limit, Rule->Interval));
	TestFalse(TEXT("No new attempt at end - 1"), Window.Record(49+Rule->Interval, Rule->Limit, Rule->Interval));
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Save patient"), UFOLDSaveGame::Encode(Save, Bytes))) return false;
	auto* Loaded = UFOLDSaveGame::Decode(Bytes);
	if (!TestTrue(TEXT("Read patient"), Loaded && Loaded->Characters.Contains(Patient))) return false;
	auto& Saved = Loaded->Characters.FindChecked(Patient).Resources.Treatment;
	if (!TestTrue(TEXT("Retains the medical skill key"), Saved.Contains(Rule->Action))) return false;
	TestEqual(TEXT("No reset on load"), Saved.FindChecked(Rule->Action).Left(55, Rule->Limit), 0);
	TestTrue(TEXT("At reset minute"), Saved.FindChecked(Rule->Action).Record(50+Rule->Interval, Rule->Limit, Rule->Interval));
	TestEqual(TEXT("No healing at full HP"), FOLDTreatment::Healing(6,0), 0);
	TestEqual(TEXT("Clamp to one missing point"), FOLDTreatment::Healing(6,1), 1);
	TestEqual(TEXT("Respect configured power"), FOLDTreatment::Healing(6,21), 6);
	TestTrue(TEXT("Last successful roll"), FOLDTreatment::Succeeds(70, 70));
	TestFalse(TEXT("First failed roll"), FOLDTreatment::Succeeds(71, 70));
	return true;
}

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
	TArray<FFOLDInteractionOption> Options;
	FOLDInteraction::SortAndDeduplicate(Options);
	TestTrue(TEXT("No empty option"), Options.IsEmpty());
	Options = {Open, Duplicate};
	FOLDInteraction::SortAndDeduplicate(Options);
	TestEqual(TEXT("One action one row"), Options.Num(), 1);
	Options = {Inspect, Duplicate, Open};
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
	Changed.Ability = UFOLDTalkInteraction::StaticClass();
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
	Option.Ability = UFOLDTalkInteraction::StaticClass();
	Option.RequiredTags.AddTag(FOLDTags::Player);
	Option.BlockedTags.AddTag(FOLDTags::Interact);
	FFOLDRuleScope Scope(nullptr);
	FGameplayTagContainer Tags;
	TestFalse(TEXT("Requires player"), Option.Allows(Tags, Scope));
	Tags.AddTag(FOLDTags::Player);
	TestTrue(TEXT("Valid option"), Option.Allows(Tags, Scope));
	Option.Label = FText::FromString(TEXT(" \t "));
	TestFalse(TEXT("Whitespace has no menu slot"), Option.Allows(Tags, Scope));
	Option.Label = FText::FromString(TEXT("Use"));
	auto& Check = Option.Condition.Rules.Groups.AddDefaulted_GetRef().Checks.AddDefaulted_GetRef();
	Check.Source = EFOLDValue::Fact;
	Check.Tag = FOLDTags::Use;
	TestFalse(TEXT("GAS tags alone cannot bypass a condition"), Option.Allows(Tags, Scope));
	Option.Condition = {};
	Tags.AddTag(FOLDTags::Interact);
	TestFalse(TEXT("Blocked tag wins"), Option.Allows(Tags, Scope));
	Tags.RemoveTag(FOLDTags::Interact);
	Option.Ability = UFOLDGameplayAbilityInteract::StaticClass();
	TestFalse(TEXT("No recursive command"), Option.Allows(Tags, Scope));
	Option.Ability = UFOLDTalkInteraction::StaticClass();
	Option.Range = 0.f;
	TestFalse(TEXT("Range must be positive"), Option.Allows(Tags, Scope));
	FFOLDInteractionQuery Self;
	auto* Source = GetMutableDefault<AActor>();
	Self.Interactor = Source;
	Self.Hit = FHitResult(Source,nullptr,FVector::ZeroVector,FVector::UpVector);
	Self.Hit.bBlockingHit = true;
	TestTrue(TEXT("Own capsule is never an interaction target"), FOLDInteraction::Gather(Self).IsEmpty());
	const FFOLDInteractionQuery Missing;
	TestTrue(TEXT("Missing target"), FOLDInteraction::Gather(Missing).IsEmpty());
	TestFalse(TEXT("Missing target out of reach"), FOLDInteraction::InReach(Missing, 100.f));
	TestFalse(TEXT("Missing target cannot execute"), FOLDInteraction::Execute(Missing, Option));
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDInteractionCompletionTest, "FOLD.Interaction.Completion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDInteractionCompletionTest::RunTest(const FString& Parameters)
{
	auto* Actions = NewObject<UFOLDActionComponent>();
	auto* Target = NewObject<UAbilitySystemComponent>();
	const FGameplayAbilitySpec Inspect(UFOLDInspectInteraction::StaticClass(), 1);
	const FGameplayAbilitySpec Other(UFOLDTalkInteraction::StaticClass(), 1);
	const auto ID = FGuid::NewGuid();
	Actions->Active.RequestID = ID;
	Actions->Active.ActionTag = FOLDTags::Inspect;
	Actions->TrackInteraction(*Target, Inspect.Handle);
	TestTrue(TEXT("Activation alone is not completion"), Actions->GetActiveID() == ID);
	FAbilityEndedData End{nullptr, Other.Handle, false, false};
	Actions->OnAbilityEnded(End, ID);
	TestTrue(TEXT("Unrelated completion ignored"), Actions->GetActiveID() == ID);
	End.AbilitySpecHandle = Inspect.Handle;
	End.bWasCancelled = true;
	Actions->OnAbilityEnded(End, ID);
	TestFalse(TEXT("Cancellation closes the command"), Actions->GetActiveID().IsValid());
	TestFalse(TEXT("Removed listener"), Target->OnAbilityEnded.IsBoundToObject(Actions));

	Actions->Active.RequestID = FGuid::NewGuid();
	Actions->Active.ActionTag = FOLDTags::Inspect;
	Actions->TrackInteraction(*Target, Inspect.Handle);
	End.bWasCancelled = false;
	const auto Next = Actions->GetActiveID();
	Actions->OnAbilityEnded(End, ID);
	TestTrue(TEXT("Late callback cannot finish another use of the same handle"), Actions->GetActiveID() == Next);
	Actions->OnAbilityEnded(End, Next);
	Actions->OnAbilityEnded(End, Next);
	Actions->Active.RequestID = FGuid::NewGuid();
	Actions->Active.ActionTag = FOLDTags::Give;
	Actions->TrackInteraction(*Target, Inspect.Handle);
	const auto Pending = Actions->GetActiveID();
	Actions->OnExecutorEndPlay(nullptr, EEndPlayReason::Destroyed);
	TestFalse(TEXT("Loss of executor invalidates receipt"), Actions->GetActiveID().IsValid());
	Actions->OnAbilityEnded(End, Pending);
	TestFalse(TEXT("Callback after destruction ignored"), Actions->GetActiveID().IsValid());
	TestTrue(TEXT("First client token"), Actions->Remember(ID));
	TestFalse(TEXT("Duplicate token rejected"), Actions->Remember(ID));
	FFOLDActionPreview View;
	View.MoveAP = 2;
	View.ActionAP = 3;
	TestFalse(TEXT("Not enough AP after approach"), View.CanAfford(4));
	TestTrue(TEXT("Exact budget"), View.CanAfford(5));
	TestFalse(TEXT("Confirmed interaction does not restart approach"), Actions->GetActiveID().IsValid());
	TestFalse(TEXT("Success also releases listener"), Target->OnAbilityEnded.IsBoundToObject(Actions));
	return true;
}
#endif
