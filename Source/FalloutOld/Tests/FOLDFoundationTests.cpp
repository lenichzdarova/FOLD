#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Character/FOLDCharacterInstance.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Engine/GameInstance.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/FOLDGameplayTags.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "Items/FOLDItem.h"
#include "GameplayAbilities/FOLDGameplayEffectContext.h"
#include "GameplayAbilities/FOLDAbilityTagRelationshipMapping.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDRegistryTest, "FOLD.Character.Registry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDRegistryTest::RunTest(const FString& Parameters)
{
	auto* GI = NewObject<UGameInstance>();
	auto* Registry = NewObject<UFOLDEntitySubsystem>(GI);
	auto* Definition = NewObject<UFOLDCharacterDefinition>();
	Definition->bDeriveResources = false;
	Definition->InitialHealth = 47;
	Definition->InitialActionPoints = 6;
	const FGuid ID = FGuid::NewGuid();
	auto* First = Registry->ResolveCharacter(ID, Definition);
	if (!TestNotNull(TEXT("Created"), First)) return false;
	TestEqual(TEXT("Template HP"), First->Snapshot.Health, 47.f);
	TestEqual(TEXT("Template AP"), First->Snapshot.ActionPoints, 6.f);
	First->Snapshot.Health = 12.f;
	TestTrue(TEXT("Rebinding preserves identity"), First == Registry->ResolveCharacter(ID, Definition));
	TestEqual(TEXT("Rebinding preserves HP"), First->Snapshot.Health, 12.f);
	auto* Other = Registry->ResolveCharacter(FGuid::NewGuid(), Definition);
	if (!TestNotNull(TEXT("Second instance"), Other)) return false;
	TestEqual(TEXT("Same template, independent state"), Other->Snapshot.Health, 47.f);
	TestNull(TEXT("Invalid GUID rejected"), Registry->ResolveCharacter(FGuid(), Definition));
	Registry->ResetForNewGame();
	TestNull(TEXT("A new campaign starts empty"), Registry->FindCharacter(ID));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDPartyTest, "FOLD.Character.PartyIdentity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDPartyTest::RunTest(const FString& Parameters)
{
	auto* Party = NewObject<UFOLDParty>();
	const FGuid A = FGuid::NewGuid(), B = FGuid::NewGuid();
	Party->AddMember(B);
	Party->BindPlayer(A);
	Party->AddMember(B);
	TestTrue(TEXT("Leader first, no duplicates"), Party->GetMembers() == TArray<FGuid>{A, B});
	Party->RemoveMember(A);
	TestTrue(TEXT("Cannot dismiss leader"), Party->ContainsMember(A));
	Party->RemoveMember(B);
	TestFalse(TEXT("Companion stays on map"), Party->ContainsMember(B));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDCostTest, "FOLD.Abilities.ResourceCosts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDCostTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Character = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto* Ammo = NewObject<UFOLDItemDefinition>();
	Ammo->MaxStackSize = 5;
	TestNull(TEXT("Reject oversized stack"), Registry->CreateItem(Ammo, 6));
	auto* Stack = Registry->CreateItem(Ammo, 5);
	if (!TestTrue(TEXT("Add stack"), Character && Character->AddItem(Stack))) return false;
	TestFalse(TEXT("Cannot add twice"), Character->AddItem(Stack));
	TestFalse(TEXT("No duplicate owners"), Registry->ResolveCharacter(FGuid::NewGuid(), nullptr)->AddItem(Stack));

	auto* Cost = NewObject<UFOLDAbilityCostAmmo>();
	Cost->Item = Ammo;
	Cost->Amount = 3;
	FFOLDCostPlan Plan;
	TestFalse(TEXT("Reject non-ammo definition"), Cost->Accumulate(Plan));
	Ammo->bAmmunition = true;
	TestTrue(TEXT("Two costs"), Cost->Accumulate(Plan) && Cost->Accumulate(Plan));
	FGameplayTagContainer Failures;
	TestFalse(TEXT("Five rounds cannot pay twice"), Plan.CanAffordItems(Character, &Failures));
	TestTrue(TEXT("Report ammunition failure"), Failures.HasTagExact(FOLDTags::CostAmmo));
	TestTrue(TEXT("Second stack"), Character->AddItem(Registry->CreateItem(Ammo, 1)));
	TestTrue(TEXT("Six rounds cover the total"), Plan.CanAffordItems(Character, nullptr));
	TestEqual(TEXT("Checking never consumes"), Stack->GetQuantity(), 5);
	auto* Points = NewObject<UFOLDAbilityCostActionPoints>();
	Points->Amount = 2;
	TestTrue(TEXT("Sum AP"), Points->Accumulate(Plan) && Points->Accumulate(Plan) && Plan.ActionPoints == 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDTagRelationshipTest, "FOLD.Abilities.TagRelationships",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDTagRelationshipTest::RunTest(const FString& Parameters)
{
	auto* Mapping = NewObject<UFOLDAbilityTagRelationshipMapping>();
	auto& Rule = Mapping->Rules.AddDefaulted_GetRef();
	Rule.AbilityTag = FOLDTags::Interact;
	Rule.Required.AddTag(FOLDTags::Player);
	Rule.BlockedBy.AddTag(FOLDTags::Dead);
	Rule.Blocks.AddTag(FOLDTags::Use);
	Rule.Cancels.AddTag(FOLDTags::MoveToLocation);
	FGameplayTagContainer Tags, Owned, Blocks, Cancels;
	Tags.AddTag(FOLDTags::Interact);
	TestFalse(TEXT("Missing required tag"), Mapping->Allows(Tags, Owned));
	Owned.AddTag(FOLDTags::Player);
	TestTrue(TEXT("Meets requirements"), Mapping->Allows(Tags, Owned));
	Owned.AddTag(FOLDTags::Dead);
	TestFalse(TEXT("Blocked tag"), Mapping->Allows(Tags, Owned));
	Mapping->Expand(Tags, Blocks, Cancels);
	TestTrue(TEXT("Adds blocks"), Blocks.HasTagExact(FOLDTags::Use));
	TestTrue(TEXT("Adds cancellations"), Cancels.HasTagExact(FOLDTags::MoveToLocation));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDContextTest, "FOLD.Abilities.ContextCopy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDContextTest::RunTest(const FString& Parameters)
{
	FFOLDGameplayEffectContext Original;
	Original.SourceID = FGuid::NewGuid();
	Original.ActionID = FGuid::NewGuid();
	Original.AddHitResult(FHitResult());
	TUniquePtr<FFOLDGameplayEffectContext> Copy(Original.Duplicate());
	TestTrue(TEXT("Copy IDs"), Copy->SourceID == Original.SourceID && Copy->ActionID == Original.ActionID);
	TestTrue(TEXT("Own hit data"), Copy->GetHitResult() && Copy->GetHitResult() != Original.GetHitResult());
	return true;
}
#endif
