#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FOLDCharacterInstance.h"
#include "Combat/FOLDCombatRules.h"
#include "Combat/FOLDTurnManager.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/GameInstance.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Misc/AutomationTest.h"
#include "SaveGame/FOLDSaveGame.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDCombatEquipmentTest, "FOLD.Combat.Equipment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDCombatEquipmentTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Character = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto& Inventory = *Character->Inventory;
	auto* Ammo = NewObject<UFOLDItemDefinition>();
	Ammo->bAmmunition = true;
	Ammo->MaxStackSize = 10;
	Ammo->Mass = 2;
	auto* Gun = NewObject<UFOLDItemDefinition>();
	auto* Policy = NewObject<UFOLDEquipmentFragment>(Gun);
	Policy->Slots.AddTag(FOLDTags::MainHand);
	Policy->Slots.AddTag(FOLDTags::OffHand);
	Gun->Fragments.Add(Policy);
	auto* Weapon = NewObject<UFOLDWeaponFragment>(Gun);
	Gun->Mass = 300;
	Weapon->Capacity = 5;
	Weapon->Ammunition = Ammo;
	Gun->Fragments.Add(Weapon);
	auto* First = Registry->CreateItem(Gun, 1);
	auto* Second = Registry->CreateItem(Gun, 1);
	if (!TestTrue(TEXT("Fill both slots"), Inventory.Add(First) && Inventory.Add(Second)
		&& Inventory.Equip(First) && Inventory.Equip(Second))) return false;
	TestFalse(TEXT("No duplicate equipment"), Inventory.Equip(First));
	TestTrue(TEXT("Ammo"), Inventory.Add(Registry->CreateItem(Ammo, 7)));
	TestEqual(TEXT("Two equipped guns and seven loose rounds"), Inventory.Load().Current, int64(614));
	TestTrue(TEXT("Reload"), Inventory.Reload() && First->GetRounds() == 5 && Inventory.Count(Ammo) == 2);
	TestEqual(TEXT("Reload preserves total mass"), Inventory.Load().Current, int64(614));
	TestFalse(TEXT("No partial burst"), Inventory.Fire(First, 6));
	TestTrue(TEXT("Other hand"), Inventory.SwitchHand() && Inventory.Gear().Weapon() == Second);
	TestFalse(TEXT("Inactive gun"), Inventory.Fire(First, 1));
	TestTrue(TEXT("Partial magazine"), Inventory.Reload() && Second->GetRounds() == 2 && !Inventory.Count(Ammo));
	TestTrue(TEXT("Independent magazines"), Inventory.Fire(Second, 2) && First->GetRounds() == 5);
	TestEqual(TEXT("Spent rounds leave carried mass"), Inventory.Load().Current, int64(610));
	TestFalse(TEXT("Empty"), Inventory.Fire(Second, 1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDCombatRulesTest, "FOLD.Combat.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDCombatRulesTest::RunTest(const FString& Parameters)
{
	const auto* Rules = GetDefault<UFOLDCombatRules>();
	TestTrue(TEXT("Unarmed defaults"), Rules->Unarmed.Skill.IsValid() && Rules->Unarmed.Cost > 0);
	TestTrue(TEXT("Head available"), Rules->Zones.Contains(EFOLDBodyPart::Head));
	FFOLDTurnManager Turns;
	auto Initiative = [](int Index) { return Index; };
	TestEqual(TEXT("Initiator first"), Turns.Advance(2, Initiative, 0), 0);
	TestEqual(TEXT("Join queued"), Turns.Advance(3, Initiative, 0), 1);
	TestEqual(TEXT("Recompute order"), Turns.Advance(3, Initiative, 0), 2);
	TestEqual(TEXT("Second round"), Turns.Round(), 2);
	auto* Save = NewObject<UFOLDSaveGame>();
	Save->Version = 5;
	const FGuid ID = FGuid::NewGuid();
	Save->Items.Add(ID).Rounds = 2;
	TestTrue(TEXT("Old magazines empty"), Save->Migrate() && Save->Items.FindChecked(ID).Rounds == 0);
	return true;
}
#endif
