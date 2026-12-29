#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityInteract.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityMove.h"
#include "GameplayAbilities/Abilities/FOLDInteractionAbilities.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "GameplayAbilities/Attributes/FOLDSpecialSet.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "Items/FOLDItem.h"
#include "GameplayEffect.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "Engine/StaticMeshActor.h"

namespace
{
	UFOLDAbilitySystemComponent* CreateTestAbilitySystem(UWorld& World)
	{
		auto* Actor = World.SpawnActor<AStaticMeshActor>();
		if (!Actor) return nullptr;
		auto* ASC = NewObject<UFOLDAbilitySystemComponent>(Actor);
		Actor->AddInstanceComponent(ASC);
		ASC->RegisterComponent();
		ASC->InitializeCharacter(*Actor);
		return ASC;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDSpecialEffectTest, "FOLD.Progression.TemporaryEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDSpecialEffectTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* ASC = CreateTestAbilitySystem(*World);
	if (!TestNotNull(TEXT("ASC"), ASC)) return false;
	auto* Character = NewObject<UFOLDCharacterInstance>();
	Character->Progression.Attributes.Perception = 9;
	Character->Apply(*ASC);
	const auto* Special = ASC->GetSet<UFOLDSpecialSet>();
	if (!TestNotNull(TEXT("SPECIAL set"), Special)) return false;

	auto* Effect = NewObject<UGameplayEffect>();
	Effect->DurationPolicy = EGameplayEffectDurationType::Infinite;
	auto& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UFOLDSpecialSet::GetPerceptionAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(3.f));
	const auto Handle = ASC->ApplyGameplayEffectToSelf(Effect, 1.f, ASC->MakeEffectContext());
	if (!TestTrue(TEXT("Active modifier"), Handle.IsValid())) return false;
	TestEqual(TEXT("Clamped effective SPECIAL"), Special->Read().Perception, 10);
	Character->Capture(*ASC);
	TestEqual(TEXT("Saved base unaffected"), Character->Progression.Attributes.Perception, 9);
	ASC->RemoveActiveGameplayEffect(Handle);
	TestEqual(TEXT("Remove restores permanent base"), Special->Read().Perception, 9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDGrantSourcesTest, "FOLD.Abilities.GrantSources",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDGrantSourcesTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* ASC = CreateTestAbilitySystem(*World);
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Character = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	if (!TestNotNull(TEXT("ASC"), ASC) || !TestNotNull(TEXT("Character"), Character)) return false;
	auto& Inventory = *Character->Inventory;
	Inventory.BindAbilities(ASC);

	const TSubclassOf<UGameplayAbility> Shared = UFOLDInspectInteraction::StaticClass();
	const TSubclassOf<UGameplayAbility> Unique = UFOLDDoorInteraction::StaticClass();
	const TSubclassOf<UGameplayAbility> Innate = UFOLDTalkInteraction::StaticClass();
	const FGuid BaseID = FGuid::NewGuid();
	ASC->GrantAbilities(BaseID, *Character, {Innate});
	auto Equip = [&](FGameplayTag Slot, const TArray<TSubclassOf<UGameplayAbility>>& Types)
	{
		auto* Definition = NewObject<UFOLDItemDefinition>();
		Definition->Slot = Slot;
		Definition->Abilities = NewObject<UFOLDAbilitySet>();
		Definition->Abilities->Abilities = Types;
		auto* Item = Registry->CreateItem(Definition, 1);
		return Inventory.Add(Item) && Inventory.Equip(Item);
	};

	if (!TestTrue(TEXT("Equip first"), Equip(FOLDTags::Use, {Shared, Innate, Shared}))) return false;
	const auto* First = ASC->FindAbilitySpecFromClass(Shared);
	if (!TestNotNull(TEXT("Shared spec"), First)) return false;
	const auto Handle = First->Handle;
	TestTrue(TEXT("Item is the source"), First->SourceObject.Get() == Inventory.GetEquipped(FOLDTags::Use));
	if (!TestTrue(TEXT("Equip second"), Equip(FOLDTags::Inspect, {Shared, Unique}))) return false;
	const auto* Second = ASC->FindAbilitySpecFromClass(Unique);
	if (!TestNotNull(TEXT("Unique spec"), Second)) return false;
	const auto UniqueHandle = Second->Handle;
	TestEqual(TEXT("One spec per class"), ASC->GetActivatableAbilities().Num(), 3);
	TestTrue(TEXT("Unequip first"), Inventory.Unequip(FOLDTags::Use));
	const auto* Remaining = ASC->FindAbilitySpecFromHandle(Handle);
	if (!TestNotNull(TEXT("Shared handle is stable"), Remaining)) return false;
	TestTrue(TEXT("Remaining source takes over"), Remaining->SourceObject.Get() == Inventory.GetEquipped(FOLDTags::Inspect));
	TestNotNull(TEXT("Unrelated handle survives"), ASC->FindAbilitySpecFromHandle(UniqueHandle));
	TestTrue(TEXT("Unequip last"), Inventory.Unequip(FOLDTags::Inspect));
	TestNull(TEXT("Last owner removed"), ASC->FindAbilitySpecFromClass(Shared));
	TestNull(TEXT("Unique ability removed"), ASC->FindAbilitySpecFromClass(Unique));
	TestNotNull(TEXT("Character still owns its ability"), ASC->FindAbilitySpecFromClass(Innate));

	TestTrue(TEXT("Equip again"), Equip(FOLDTags::Use, {Innate}));
	ASC->RevokeAbilities(BaseID);
	TestNotNull(TEXT("Equipment outlives character grant"), ASC->FindAbilitySpecFromClass(Innate));
	Inventory.BindAbilities(nullptr);
	TestNull(TEXT("Unbind revokes item"), ASC->FindAbilitySpecFromClass(Innate));
	Inventory.BindAbilities(ASC);
	Inventory.BindAbilities(ASC);
	TestEqual(TEXT("Rebind once"), ASC->GetActivatableAbilities().Num(), 1);
	Inventory.BindAbilities(nullptr);

	const auto External = ASC->GiveAbility(FGameplayAbilitySpec(Shared, 1));
	ASC->GrantAbilities(BaseID, *Character, {Shared});
	ASC->RevokeAbilities(BaseID);
	TestNotNull(TEXT("External spec untouched"), ASC->FindAbilitySpecFromHandle(External));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDActionPointTest, "FOLD.Abilities.ActionPoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDActionPointTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* ASC = CreateTestAbilitySystem(*World);
	if (!TestNotNull(TEXT("ASC"), ASC)) return false;
	ASC->SetNumericAttributeBase(UFOLDActionPointSet::GetMaxPointsAttribute(), 8.f);
	ASC->SetNumericAttributeBase(UFOLDActionPointSet::GetCurrentPointsAttribute(), 8.f);
	auto Available = [ASC]() { return FFOLDCostPlan::AvailableActionPoints(*ASC); };

	bool bExecuted = false;
	TestFalse(TEXT("Reject unaffordable action"), FFOLDCostPlan::TrySpendForAction(*ASC, 9, [&]()
	{
		bExecuted = true;
		return true;
	}));
	TestFalse(TEXT("No execution on refusal"), bExecuted);
	TestFalse(TEXT("Reject negative price"), FFOLDCostPlan(-1).TrySpend(*ASC));
	TestEqual(TEXT("No debit on refusal"), Available(), 8);
	TestTrue(TEXT("Pay once"), FFOLDCostPlan::TrySpendForAction(*ASC, 3, []() { return true; }));
	TestEqual(TEXT("After success"), Available(), 5);
	TestFalse(TEXT("Failed attack"), FFOLDCostPlan::TrySpendForAction(*ASC, 4, [&]()
	{
		TestEqual(TEXT("Debit before damage"), Available(), 1);
		TestTrue(TEXT("Independent debit"), FFOLDCostPlan(1).TrySpend(*ASC));
		return false;
	}));
	TestEqual(TEXT("Refund only attack"), Available(), 4);

	FFOLDMovePlan Route;
	Route.Steps.SetNum(3);
	Route.SetStepCosts(1, true);
	TestEqual(TEXT("Alignment is free"), Route.CostForStep(0), 0);
	TestEqual(TEXT("Two cells quoted"), Route.ActionPoints, 2);
	TestTrue(TEXT("First completed cell"), FFOLDCostPlan(Route.CostForStep(1)).TrySpend(*ASC));
	TestEqual(TEXT("Untraveled portion"), Route.RemainingCost(2), 1);
	TestEqual(TEXT("No upfront route charge"), Available(), 3);
	Route.SetStepCosts(2, false);
	TestEqual(TEXT("First node in adjacent cell"), Route.CostForStep(0), 2);
	TestEqual(TEXT("All cells charged"), Route.ActionPoints, 6);
	TestEqual(TEXT("No cost left at destination"), Route.RemainingCost(3), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDTurnBudgetTest, "FOLD.Abilities.TurnBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDTurnBudgetTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* ASC = CreateTestAbilitySystem(*World);
	if (!TestNotNull(TEXT("ASC"), ASC)) return false;

	const auto Maximum = UFOLDActionPointSet::GetMaxPointsAttribute();
	const auto Current = UFOLDActionPointSet::GetCurrentPointsAttribute();
	ASC->SetNumericAttributeBase(Maximum, 8.f);
	ASC->SetNumericAttributeBase(Current, 2.f);
	UFOLDActionPointSet::Refill(*ASC);
	TestEqual(TEXT("Discard previous remainder"), FFOLDCostPlan::AvailableActionPoints(*ASC), 8);

	auto ModifyMaximum = [&](float Amount)
	{
		auto* Effect = NewObject<UGameplayEffect>();
		Effect->DurationPolicy = EGameplayEffectDurationType::Infinite;
		auto& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = Maximum;
		Modifier.ModifierOp = EGameplayModOp::Additive;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Amount));
		return ASC->ApplyGameplayEffectToSelf(Effect, 1.f, ASC->MakeEffectContext());
	};
	const auto Bonus = ModifyMaximum(2.f);
	TestEqual(TEXT("Increasing cap does not refill mid-turn"), FFOLDCostPlan::AvailableActionPoints(*ASC), 8);
	UFOLDActionPointSet::Refill(*ASC);
	TestEqual(TEXT("Temporary bonus spendable"), FFOLDCostPlan::AvailableActionPoints(*ASC), 10);
	auto* Character = NewObject<UFOLDCharacterInstance>();
	Character->Capture(*ASC);
	TestEqual(TEXT("Saved points respect permanent maximum"), Character->Snapshot.ActionPoints, 8.f);
	TestEqual(TEXT("Maximum remains permanent"), Character->Snapshot.MaxActionPoints, 8.f);
	ASC->RemoveActiveGameplayEffect(Bonus);
	TestEqual(TEXT("Bonus expires"), FFOLDCostPlan::AvailableActionPoints(*ASC), 8);

	const auto Penalty = ModifyMaximum(-3.f);
	UFOLDActionPointSet::Refill(*ASC);
	TestEqual(TEXT("Reduced maximum"), FFOLDCostPlan::AvailableActionPoints(*ASC), 5);
	TestTrue(TEXT("Spend from reduced budget"), FFOLDCostPlan(1).TrySpend(*ASC));
	TestEqual(TEXT("No hidden points"), FFOLDCostPlan::AvailableActionPoints(*ASC), 4);
	ASC->RemoveActiveGameplayEffect(Penalty);
	TestEqual(TEXT("Ending a penalty does not refill"), FFOLDCostPlan::AvailableActionPoints(*ASC), 4);
	UFOLDActionPointSet::Refill(*ASC);
	TestEqual(TEXT("Next turn starts full"), FFOLDCostPlan::AvailableActionPoints(*ASC), 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDCostConfigurationTest, "FOLD.Abilities.CostConfiguration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDCostConfigurationTest::RunTest(const FString& Parameters)
{
	auto* Effect = NewObject<UGameplayEffect>();
	TestTrue(TEXT("Ordinary effect allowed"), FFOLDCostPlan::SupportsCostEffect(Effect));
	Effect->Modifiers.AddDefaulted_GetRef().Attribute = UFOLDActionPointSet::GetCurrentPointsAttribute();
	TestFalse(TEXT("Reject direct AP modifier"), FFOLDCostPlan::SupportsCostEffect(Effect));

	FString Error;
	auto* Move = NewObject<UFOLDGameplayAbilityMove>();
	auto* Approach = NewObject<UFOLDGameplayAbilityInteract>();
	auto* Use = NewObject<UFOLDInspectInteraction>();
	TestTrue(TEXT("Movement has no activation cost"), Move->ValidateCosts(Error));
	Move->AdditionalCosts.Add(NewObject<UFOLDAbilityCostActionPoints>(Move));
	Approach->AdditionalCosts.Add(NewObject<UFOLDAbilityCostActionPoints>(Approach));
	TestFalse(TEXT("Reject double payment for movement"), Move->ValidateCosts(Error));
	TestFalse(TEXT("Reject double payment for approach"), Approach->ValidateCosts(Error));

	auto* Cost = NewObject<UFOLDAbilityCostActionPoints>(Use);
	Use->AdditionalCosts.Add(Cost);
	auto* Ammo = NewObject<UFOLDAbilityCostAmmo>(Use);
	Ammo->Item = NewObject<UFOLDItemDefinition>();
	Ammo->Item->bAmmunition = true;
	Use->AdditionalCosts.Add(Ammo);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* ASC = CreateTestAbilitySystem(*World);
	if (!TestNotNull(TEXT("ASC"), ASC)) return false;
	ASC->AddLooseGameplayTag(FOLDTags::ModeExploration);
	FFOLDCostPlan Outside;
	TestTrue(TEXT("Exploration quote"), Use->BuildCostPlan(Outside, ASC));
	TestEqual(TEXT("Free outside combat"), Outside.ActionPoints, int64(0));
	TestEqual(TEXT("Ammunition remains payable"), Outside.Items.FindRef(Ammo->Item.Get()), int64(1));
	ASC->RemoveLooseGameplayTag(FOLDTags::ModeExploration);
	ASC->AddLooseGameplayTag(FOLDTags::ModeCombat);
	FFOLDCostPlan Inside;
	TestTrue(TEXT("Combat quote"), Use->BuildCostPlan(Inside, ASC));
	TestEqual(TEXT("Paid in combat"), Inside.ActionPoints, int64(1));
	Cost->Amount = MAX_int32;
	Use->AdditionalCosts.Add(NewObject<UFOLDAbilityCostActionPoints>(Use));
	TestFalse(TEXT("Reject overflowing total"), Use->ValidateCosts(Error));
	TestTrue(TEXT("Identify the offending entry"), Error.Contains(TEXT("AdditionalCosts[2]")));
	return true;
}

#endif
