#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Actions/FOLDActionComponent.h"
#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/GameInstance.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "Items/FOLDItem.h"
#include "Misc/AutomationTest.h"
#include "Rules/FOLDRuleChanges.h"
#include "Rules/FOLDRuleScope.h"
#include "Serialization/MemoryReader.h"
#include "Story/FOLDJournal.h"

namespace
{
	FFOLDPredicate& AddRequirement(FFOLDCondition& Condition, EFOLDValue Source, int32 Threshold)
	{
		auto& Check = Condition.Rules.Groups.AddDefaulted_GetRef().Checks.AddDefaulted_GetRef();
		Check.Source = Source;
		Check.Threshold = Threshold;
		return Check;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDSharedGateTest, "FOLD.Rules.ActionAndTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDSharedGateTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Hero = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto* Target = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto* Actions = NewObject<UFOLDActionComponent>();
	auto& Condition = Actions->Rules.Add(FOLDTags::Use).Condition;
	AddRequirement(Condition, EFOLDValue::Intelligence, 6);
	AddRequirement(Condition, EFOLDValue::Health, 10).bUseNPC = true;
	Condition.Rules.Groups.Last().bNegate = true;

	Hero->Progression.Attributes.Intelligence = 6;
	Target->Snapshot.Health = 9;
	FFOLDRuleScope NoTarget(Hero);
	TestFalse(TEXT("Missing target cannot satisfy NOT"), Actions->MeetsRule(FOLDTags::Use, NoTarget));
	FFOLDRuleScope Before(Hero, Target);
	TestTrue(TEXT("Offline instances use saved HP"), Actions->MeetsRule(FOLDTags::Use, Before));
	Target->Snapshot.Health = 11;
	TestTrue(TEXT("One evaluation is stable"), Actions->MeetsRule(FOLDTags::Use, Before));
	FFOLDCondition Local;
	AddRequirement(Local, EFOLDValue::Local, 0).Tag = FOLDTags::Inspect;
	TestFalse(TEXT("No dialogue locals outside a conversation"), Before.Meets(Local));
	FFOLDRuleScope After(Hero, Target);
	TestFalse(TEXT("Recheck after movement"), Actions->MeetsRule(FOLDTags::Use, After));
	TestTrue(TEXT("Other actions are independent"), Actions->MeetsRule(FOLDTags::Inspect, After));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDItemGateTest, "FOLD.Rules.ItemOperations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDItemGateTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Owner = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto* Other = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto* Type = NewObject<UFOLDItemDefinition>();
	Type->Slot = FOLDTags::Use;
	auto* Fragment = NewObject<UFOLDItemRulesFragment>(Type);
	Type->Fragments.Add(Fragment);
	auto& Gates = Fragment->Conditions;
	AddRequirement(Gates.Add(EFOLDItemOperation::PickUp), EFOLDValue::Level, 2);
	AddRequirement(Gates.Add(EFOLDItemOperation::Equip), EFOLDValue::Strength, 6);
	AddRequirement(Gates.Add(EFOLDItemOperation::Consume), EFOLDValue::Agility, 6);
	AddRequirement(Gates.Add(EFOLDItemOperation::Exchange), EFOLDValue::Charisma, 6).bUseNPC = true;

	FFOLDRuleScope Scope(Owner);
	TestFalse(TEXT("Pickup requires level"), Type->Allows(EFOLDItemOperation::PickUp, Scope));
	auto* Item = Registry->CreateItem(Type, 1);
	auto* Payment = Registry->CreateItem(NewObject<UFOLDItemDefinition>(), 1);
	if (!TestTrue(TEXT("Direct grants are independent"), Owner->AddItem(Item) && Other->AddItem(Payment))) return false;
	TestFalse(TEXT("Equip denied"), Owner->Inventory->CanEquip(Item) || Owner->Inventory->Equip(Item));
	Owner->Progression.Attributes.Strength = 6;
	TestTrue(TEXT("Eligible"), Owner->Inventory->CanEquip(Item) && Owner->Inventory->Equip(Item));
	TestTrue(TEXT("Unequip remains possible"), Owner->Inventory->Unequip(Type->Slot));

	FFOLDCostPlan Cost;
	Cost.Items.Add(Type, 1);
	TestFalse(TEXT("GAS and direct use agree"), Cost.CanAffordItems(Owner, nullptr) || Owner->ConsumeItems(Type, 1));
	TestFalse(TEXT("Preview rejects second transfer"), Other->Inventory->CanExchange(Owner->Inventory, { Payment }, { Item }));
	TestFalse(TEXT("Denied second transfer"), Other->Inventory->Exchange(Owner->Inventory, { Payment }, { Item }));
	TestTrue(TEXT("Both holders unchanged"), Item->GetHolderID() == Owner->GetInstanceID()
		&& Payment->GetHolderID() == Other->GetInstanceID());
	Other->Progression.Attributes.Charisma = 6;
	TestTrue(TEXT("Recipient satisfies exchange"), Other->Inventory->Exchange(Owner->Inventory, { Payment }, { Item }));
	Other->Progression.Attributes.Agility = 6;
	TestTrue(TEXT("New owner can spend"), Cost.CanAffordItems(Other, nullptr) && Other->ConsumeItems(Type, 1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDQuestGateTest, "FOLD.Rules.QuestStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDQuestGateTest::RunTest(const FString& Parameters)
{
	auto* Story = NewObject<UFOLDStoryDefinition>();
	Story->Entry = TEXT("Start");
	Story->Nodes.Add(Story->Entry).Choices.Add(TEXT("End"));
	AddRequirement(Story->StartCondition, EFOLDValue::Fact, 1).Tag = FOLDTags::Inspect;
	FFOLDRulePlan Plan;
	FFOLDChanges Batch;
	FFOLDRuleChange Start;
	Start.Kind = EFOLDChange::StartQuest;
	Start.Quest = Story;
	Batch.Actions.Add(Start);
	TestFalse(TEXT("No quest before required fact"), Plan.Apply(Batch));
	Plan.State.bHasWorld = false;
	Plan.State.Facts.AddTag(FOLDTags::Inspect);
	TestFalse(TEXT("Missing world cannot satisfy a fact"), Plan.Apply(Batch));
	Plan.State.Facts.RemoveTag(FOLDTags::Inspect);
	Plan.State.bHasWorld = true;
	TestFalse(TEXT("No partial registration"), Plan.State.Quests.Contains(Story));
	FFOLDRuleChange Unlock;
	Unlock.Kind = EFOLDChange::SetFact;
	Unlock.Tag = FOLDTags::Inspect;
	Batch.Actions.Insert(Unlock, 0);
	TestTrue(TEXT("Staged facts are visible"), Plan.Apply(Batch) && Plan.State.Quests.FindRef(Story) == Story->Entry);
	TestFalse(TEXT("Cannot restart"), Plan.Apply(Batch));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDLegacyGateTest, "FOLD.Rules.LegacyConditions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDLegacyGateTest::RunTest(const FString& Parameters)
{
	FFOLDCondition Gate;
	Gate.Required.AddTag(FOLDTags::Use);
	Gate.Forbidden.AddTag(FOLDTags::Inspect);
	Gate.Skill = FOLDTags::Player;
	Gate.Rank = 25;
	Gate.Faction = FOLDTags::OpenDoor;
	Gate.MinimumReputation = -5;

	TArray<uint8> Bytes;
	FMemoryReader Loading(Bytes);
	Gate.PostSerialize(Loading);
	Gate.PostSerialize(Loading);
	TestTrue(TEXT("Migration is idempotent"), Gate.Rules.Groups.Num() == 1 && Gate.Required.IsEmpty());
	FFOLDRuleContext Inputs;
	Inputs.Facts.AddTag(FOLDTags::Use);
	Inputs.Reputation.Add(FOLDTags::OpenDoor, -5);
	TestFalse(TEXT("Skill required"), Gate.Rules.Meets(Inputs));
	Inputs.Hero.Skills.Add(FOLDTags::Player, 25);
	TestTrue(TEXT("Legacy thresholds inclusive"), Gate.Rules.Meets(Inputs));
	Inputs.Facts.AddTag(FOLDTags::Inspect);
	TestFalse(TEXT("Forbidden tag retained"), Gate.Rules.Meets(Inputs));
	return true;
}
#endif
