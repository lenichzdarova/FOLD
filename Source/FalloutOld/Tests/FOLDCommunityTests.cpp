#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/GameInstance.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Misc/AutomationTest.h"
#include "World/FOLDCommunity.h"
#include "World/FOLDWorldSnapshot.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDRoutineTest, "FOLD.World.Routines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDRoutineTest::RunTest(const FString& Parameters)
{
	auto* Profile = NewObject<UFOLDCommunityFragment>();
	Profile->Schedule.Add({18, 6, FVector::ZeroVector, false});
	TestTrue(TEXT("Night shift crosses midnight"), Profile->Shift(18 * 60) && Profile->Shift(24 * 60));
	TestNull(TEXT("End hour excluded"), Profile->Shift(30 * 60));
	TestNull(TEXT("No earlier shift"), Profile->Shift(18 * 60 - 1));

	FFOLDWorldState State;
	FFOLDConsequence Crime;
	Crime.KarmaDelta = -15;
	TestTrue(TEXT("Unobserved"), State.Apply(Crime) && State.Karma == -15 && State.Reputation.IsEmpty());
	Crime.Faction = FOLDTags::Settlers;
	Crime.ReputationDelta = -15;
	TestTrue(TEXT("Witnessed"), State.Apply(Crime) && State.Karma == -30
		&& State.Reputation.FindRef(FOLDTags::Settlers) == -15);
	FFOLDConsequence Relief;
	Relief.KarmaDelta = 5;
	TestTrue(TEXT("Delayed effect"), State.Schedule(60, Relief).IsValid());
	auto Restored = State;
	TestTrue(TEXT("No early trigger"), Restored.Advance(59) && Restored.Karma == -30);
	TestTrue(TEXT("Exactly once"), Restored.Advance(1) && Restored.Advance(60)
		&& Restored.Karma == -25 && Restored.Events.IsEmpty() && Restored.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDCreationTest, "FOLD.Progression.Creation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDCreationTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Type = NewObject<UFOLDCharacterDefinition>();
	Type->CreationBudget = 6;
	FFOLDProgression Invalid;
	TestFalse(TEXT("Budget below minimum"), Type->BuildProgression(Invalid));
	Type->CreationBudget = 40;
	auto* Hero = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
	if (!TestNotNull(TEXT("Character"), Hero)) return false;
	FFOLDAttributes Stats;
	FGameplayTagContainer Skills;
	Skills.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Character.Skills.Passive.Speech")));
	TestFalse(TEXT("Unspent points"), Hero->FinalizeCreation(Stats, Skills));
	Stats.Strength = 10;
	Stats.Agility = 6;
	TestFalse(TEXT("Over budget"), Hero->FinalizeCreation(Stats, Skills));
	Stats.Agility = 5;
	const float PreviousAP = Hero->Snapshot.ActionPoints;
	TestTrue(TEXT("Finalize"), Hero->FinalizeCreation(Stats, Skills));
	TestTrue(TEXT("Stats without turn refresh"), Hero->Progression.Attributes.Strength == 10
		&& Hero->Progression.TaggedSkills == Skills && Hero->Snapshot.ActionPoints <= PreviousAP);
	TestFalse(TEXT("Only once"), Hero->FinalizeCreation(Stats, Skills));
	return true;
}
#endif
