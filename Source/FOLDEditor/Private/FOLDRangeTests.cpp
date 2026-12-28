#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FOLDCharacterInstance.h"
#include "Dialogue/FOLDDialogueSession.h"
#include "Engine/GameInstance.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDLoadout.h"
#include "Misc/AutomationTest.h"
#include "SaveGame/FOLDSaveGame.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDRangeTest, "FOLD.Range.Progression",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDRangeTest::RunTest(const FString& Parameters)
{
	auto* HeroType = LoadObject<UFOLDCharacterDefinition>(nullptr,
		TEXT("/Game/Characters/Definitions/DA_RangeHero.DA_RangeHero"));
	auto* GuardType = LoadObject<UFOLDCharacterDefinition>(nullptr,
		TEXT("/Game/Characters/Definitions/DA_CheckpointGuard.DA_CheckpointGuard"));
	if (!TestNotNull(TEXT("Hero template"), HeroType) || !TestNotNull(TEXT("Guard template"), GuardType)) return false;
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	const auto ID = FGuid::NewGuid();
	auto* Hero = Registry->ResolveCharacter(ID, HeroType);
	auto* Guard = Registry->ResolveCharacter(FGuid::NewGuid(), GuardType);
	if (!TestNotNull(TEXT("Created hero"), Hero) || !TestNotNull(TEXT("Created guard"), Guard)) return false;
	auto& Inventory = *Hero->Inventory;
	auto* Gun = Inventory.Gear().Weapon();
	if (!TestNotNull(TEXT("Active weapon"), Gun)) return false;
	const int32 Loaded = Gun->GetRounds();
	const int32 Stacks = Inventory.Items().Num();
	TestTrue(TEXT("Fire and swap"), Inventory.Fire(Gun, 1) && Inventory.SwitchHand());
	TestTrue(TEXT("Binding again preserves state"), Registry->ResolveCharacter(ID, HeroType) == Hero
		&& Inventory.Items().Num() == Stacks && Gun->GetRounds() == Loaded - 1 && Inventory.Gear().Weapon() != Gun);

	const auto* Offers = Cast<UFOLDDialogueFragment>(GuardType->FindFragment(UFOLDDialogueFragment::StaticClass()));
	if (!TestTrue(TEXT("Guard dialogue"), Offers && !Offers->Offers.IsEmpty() && Offers->Offers[0].Dialogue)) return false;
	const auto& Program = *Offers->Offers[0].Dialogue;
	auto Check = [&](int32 Roll, EFOLDDialogueExit Expected, FFOLDRulePlan& Plan)
	{
		FFOLDDialogueSession Session;
		Plan.State.Hero.Skills = Hero->ReadStats().Skills;
		Plan.State.Advancement = Hero->Progression.Advancement;
		if (!Session.Start(Program, Plan)) return false;
		const auto View = Session.Describe(Program, Plan.State);
		return !View.Responses.IsEmpty() && Session.Choose(Program, View.Responses[0].Token, Plan, Roll)
			&& Session.bFinished && Session.Exit == Expected;
	};
	FFOLDRulePlan Peace;
	TestTrue(TEXT("Speech success"), Check(1, EFOLDDialogueExit::Leave, Peace)
		&& Peace.State.Experience > 0 && !Peace.State.Hero.Items.IsEmpty());
	const int32 Experience = Peace.State.Experience;
	TestTrue(TEXT("No duplicate reward"), Check(1, EFOLDDialogueExit::Leave, Peace)
		&& Peace.State.Experience == Experience);
	FFOLDRulePlan Fight;
	TestTrue(TEXT("Speech failure starts combat"), Check(100, EFOLDDialogueExit::Combat, Fight)
		&& Fight.State.Experience == 0 && Fight.State.Hero.Items.IsEmpty());

	const auto* Reward = Cast<UFOLDDefeatRewardFragment>(GuardType->FindFragment(UFOLDDefeatRewardFragment::StaticClass()));
	if (!TestNotNull(TEXT("Guard reward"), Reward)) return false;
	Reward->Grant(*Hero, *Guard);
	Reward->Grant(*Hero, *Guard);
	TestTrue(TEXT("Grant XP and one stack once"), Hero->Progression.Experience == Reward->Experience
		&& Guard->Snapshot.bRewardClaimed && Inventory.Items().Num() == Stacks + 1);

	auto* Save = NewObject<UFOLDSaveGame>();
	Save->Version = UFOLDSaveGame::CurrentVersion;
	auto& Record = Save->Characters.Add(ID);
	Record.Resources = Hero->Snapshot;
	Record.Resources.Conditions.AddDefaulted_GetRef().RemainingTurns = 2;
	Record.bOffHand = true;
	Save->Items.Add(Gun->GetInstanceID()).Rounds = Gun->GetRounds();
	TArray<uint8> Bytes;
	if (!TestTrue(TEXT("Encode range state"), UFOLDSaveGame::Encode(Save, Bytes))) return false;
	auto* Restored = UFOLDSaveGame::Decode(Bytes);
	const auto* CharacterRecord = Restored ? Restored->Characters.Find(ID) : nullptr;
	const auto* ItemRecord = Restored ? Restored->Items.Find(Gun->GetInstanceID()) : nullptr;
	TestTrue(TEXT("Decode hand, injuries and rounds"), CharacterRecord && CharacterRecord->bOffHand
		&& CharacterRecord->Resources.Conditions.Num() == 1
		&& CharacterRecord->Resources.Conditions[0].RemainingTurns == 2 && ItemRecord && ItemRecord->Rounds == Loaded - 1);
	return true;
}
#endif
