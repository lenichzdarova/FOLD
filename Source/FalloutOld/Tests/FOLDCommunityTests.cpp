#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/Misc/FOLDParty.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDFollowTest, "FOLD.World.Follow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDFollowTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};
	auto* Leader = World->SpawnActor<ACharacter>(FVector(400, 50, 180), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Leader"), Leader)) return false;
	auto* Settings = NewObject<UFOLDMarchSettings>();
	Settings->ColumnSpacing = 200.f;
	const FVector Feet = Leader->GetNavAgentLocation();
	const auto Goal = Feet + Settings->Offset(EFOLDFormation::Column,0,FVector::ForwardVector,100.f);
	TestTrue(TEXT("Catch up at floor height"), Settings->NeedsMove(Feet-FVector(600,0,0),Goal)
		&& Goal.Equals(Feet-FVector(200,0,0)) && Goal.Z < Leader->GetActorLocation().Z);
	TestTrue(TEXT("A position on another floor is not the same slot"),
		Settings->NeedsMove(Feet,Feet+FVector(0,0,240)));
	TestFalse(TEXT("Keep the nearby arrival slot"), Settings->NeedsMove(Feet+FVector(0,120,0),Feet+FVector(0,135,0)));
	TestFalse(TEXT("No repeated orders near the goal"), Settings->NeedsMove(Feet-FVector(201,0,0),Goal));
	for (auto Form : {EFOLDFormation::Wedge, EFOLDFormation::Column, EFOLDFormation::Line, EFOLDFormation::Spread})
	{
		TArray<FVector> Slots{FVector::ZeroVector};
		for (int32 I=0; I<5; ++I)
		{
			const auto Slot = Settings->Offset(Form,I,FVector::ForwardVector,110.f);
			for (const FVector& Other : Slots) TestTrue(TEXT("Independent capsules"), FVector::Dist2D(Slot,Other) >= 110.f);
			Slots.Add(Slot);
			TestTrue(TEXT("Heading rotates with path"), Settings->Offset(Form,I,FVector::RightVector,110.f)
				.Equals(FVector(-Slot.Y,Slot.X,0.)));
		}
	}
	Settings->Line.Reset();
	TestTrue(TEXT("Missing slot falls back to safe column"), Settings->Offset(EFOLDFormation::Line,0,
		FVector::ForwardVector,250.f).Equals(FVector(-250,0,0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDCreationTest, "FOLD.Progression.Creation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDCreationTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Type = NewObject<UFOLDCharacterDefinition>();
	Type->Creation = NewObject<UFOLDPlayerDefaults>();
	Type->Creation->Budget = 6;
	FFOLDProgression Invalid;
	TestFalse(TEXT("Budget below minimum"), Type->BuildProgression(Invalid));
	Type->Creation->Budget = 40;
	auto* Hero = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
	if (!TestNotNull(TEXT("Character"), Hero)) return false;
	Type->Creation->Initial.Age = 18;
	Type->Creation->Initial.Name = TEXT("  Лев  ");
	Type->Creation->Initial.Gender = TEXT("Male");
	Type->Creation->Genders.Add(TEXT("Male"), FText::FromString(TEXT("Мужской")));
	auto Draft = Type->NewDraft();
	auto& Stats = Draft.Attributes;
	auto& Skills = Draft.TaggedSkills;
	TestEqual(TEXT("Five free points"), Type->CreationBudget() - Stats.Total(), 5);
	for (int32 I = 0; I < 3; ++I) Skills.AddTag(GetDefault<UFOLDProgressionSettings>()->Skills[I].Skill);
	Stats.Strength = 9;
	TestFalse(TEXT("39"), Hero->FinalizeCreation(Draft));
	Stats.Strength = 10;
	Stats.Agility = 6;
	TestFalse(TEXT("41"), Hero->FinalizeCreation(Draft));
	Stats.Agility = 5;
	const float PreviousAP = Hero->Snapshot.ActionPoints;
	TestTrue(TEXT("40"), Hero->FinalizeCreation(Draft));
	TestTrue(TEXT("Stats without turn refresh"), Hero->Progression.Attributes.Strength == 10
		&& Hero->Progression.TaggedSkills == Skills && Hero->Snapshot.ActionPoints <= PreviousAP);
	TestTrue(TEXT("Trim Cyrillic"), Hero->Identity().Name == TEXT("Лев"));
	TestFalse(TEXT("Only once"), Hero->FinalizeCreation(Draft));
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPartyCapacityTest, "FOLD.Character.PartyCapacity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPartyCapacityTest::RunTest(const FString& Parameters)
{
	auto* Party = NewObject<UFOLDParty>();
	const FGuid Leader = FGuid::NewGuid();
	const FGuid Medic = FGuid::NewGuid();
	const FGuid Stranger = FGuid::NewGuid();
	TestFalse(TEXT("Requires leader"), Party->CanChangeCompanion(Medic, true, 1));
	Party->BindPlayer(Leader);
	TestFalse(TEXT("Leader cannot be dismissed"), Party->CanChangeCompanion(Leader, false, 1));
	TestFalse(TEXT("Zero capacity"), Party->CanChangeCompanion(Medic, true, 0));
	TestTrue(TEXT("Free slot"), Party->CanChangeCompanion(Medic, true, 1));
	Party->AddMember(Medic);
	TestFalse(TEXT("No duplicate"), Party->CanChangeCompanion(Medic, true, 2));
	TestFalse(TEXT("Full party"), Party->CanChangeCompanion(Stranger, true, 1));
	TestTrue(TEXT("Can dismiss after charisma loss"), Party->CanChangeCompanion(Medic, false, 0));
	TestTrue(TEXT("Checks preserve membership"), Party->GetMembers() == TArray<FGuid>{Leader, Medic});
	return true;
}
#endif
