#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FOLDCharacterBody.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Actions/FOLDTargetAction.h"
#include "Character/FOLDCharacterInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Entities/FOLDEntityExtensionComponent.h"
#include "Entities/FOLDEntitySpawnSubsystem.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "Misc/AutomationTest.h"
#include "AIController.h"
#include "Misc/ScopeExit.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDEntityIdentityTest, "FOLD.Entity.Identity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDEntityIdentityTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Type = NewObject<UFOLDItemDefinition>();
	Type->MaxStackSize = 10;
	const FGuid ID = FGuid::NewGuid();
	auto* Stack = Registry->ResolveItem(ID, Type, 7);
	if (!TestNotNull(TEXT("Create stack for map ID"), Stack)) return false;
	TestTrue(TEXT("Definition ID belongs to the asset"), Stack->GetDefinition() == Type &&
		Stack->GetDefinitionID() == Type->GetPrimaryAssetId());
	auto* Another = Registry->CreateItem(Type);
	TestTrue(TEXT("Stacks of one type have distinct identities"), Another && Another->GetInstanceID() != ID);
	TestTrue(TEXT("Change live count"), Stack->SetQuantity(3));
	TestTrue(TEXT("Resolve existing stack"), Registry->ResolveItem(ID, Type, 7) == Stack);
	TestEqual(TEXT("Map defaults cannot refill a stack"), Stack->GetQuantity(), 3);
	TestNull(TEXT("Reject a different item definition"), Registry->ResolveItem(ID, NewObject<UFOLDItemDefinition>(), 1));
	TestNull(TEXT("Reject a different entity type"), Registry->ResolveCharacter(ID, nullptr));
	TestNull(TEXT("Reject missing GUID"), Registry->ResolveItem(FGuid(), Type, 1));
	TestTrue(TEXT("Conflict leaves original intact"), Registry->FindItem(ID) == Stack);
	TestTrue(TEXT("Release loose stack"), Registry->ReleaseItem(Stack));
	TestFalse(TEXT("Cannot revive released instance"), Stack->SetQuantity(1));
	TestNull(TEXT("Released ID no longer resolves"), Registry->FindEntity(ID));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDEntityOwnershipTest, "FOLD.Entity.Ownership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDEntityOwnershipTest::RunTest(const FString& Parameters)
{
	auto* Registry = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Other = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
	auto* Type = NewObject<UFOLDItemDefinition>();
	Type->MaxStackSize = 10;
	auto* Character = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto* First = Registry->CreateItem(Type, 5);
	auto* Last = Registry->CreateItem(Type, 3);
	if (!TestTrue(TEXT("Two stacks"), Character && Character->AddItem(First) && Character->AddItem(Last))) return false;
	const FGuid LastID = Last->GetInstanceID();
	TestFalse(TEXT("Cannot attach a foreign stack"), Character->AddItem(Other->CreateItem(Type, 1)));
	TestFalse(TEXT("Cannot release a held stack"), Registry->ReleaseItem(First));
	TestFalse(TEXT("Reject unaffordable consumption"), Character->ConsumeItems(Type, 9));
	TestTrue(TEXT("Failed operation leaves both stacks intact"), First->GetQuantity() == 5 && Last->GetQuantity() == 3);
	TestTrue(TEXT("Consume across stacks"), Character->ConsumeItems(Type, 6));
	TestEqual(TEXT("Remainder"), First->GetQuantity(), 2);
	TestNull(TEXT("Exhausted stack leaves registry"), Registry->FindItem(LastID));
	TestFalse(TEXT("Exhausted stack has no holder"), Last->GetHolderID().IsValid());
	TestFalse(TEXT("Cannot add it again"), Character->AddItem(Last));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDEntityRepresentationTest, "FOLD.Entity.Representation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDEntityRepresentationTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World"), World)) return false;
	auto* GI = NewObject<UGameInstance>();
	World->SetGameInstance(GI);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Registry = NewObject<UFOLDEntitySubsystem>(GI);
	auto* Spawn = World->GetSubsystem<UFOLDEntitySpawnSubsystem>();
	auto* Type = NewObject<UFOLDItemDefinition>();
	Type->MaxStackSize = 8;
	auto* Item = Registry->CreateItem(Type, 4);
	auto* Character = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	auto* Other = Registry->ResolveCharacter(FGuid::NewGuid(), nullptr);
	if (TestTrue(TEXT("Campaign and world services"), Spawn && Item && Character && Other))
	{
		const FGuid ID = Item->GetInstanceID();
		const FTransform At = FTransform::Identity;
		auto* First = Spawn->SpawnItem(Item, At);
		if (TestNotNull(TEXT("Spawn loose item"), First))
		{
			TestTrue(TEXT("Provider and reverse link"), IFOLDEntityProvider::Find(First) == Item && Item->GetRepresentation() == First);
			TestFalse(TEXT("Reset cannot orphan a live actor"), Registry->ResetForNewGame());
			TestFalse(TEXT("Direct add cannot duplicate a ground item"), Character->AddItem(Item));
			TestNull(TEXT("No second actor"), Spawn->SpawnItem(Item, At));
			TestFalse(TEXT("Reject stale amount"), Spawn->TakeUnits(First,Character,1,5));
			TestFalse(TEXT("No target inventory"), Spawn->TakeUnits(First,nullptr,1,4));
			TestTrue(TEXT("Pick up"), Spawn->PickUpItem(First, Character));
			TestFalse(TEXT("Repeated pickup"), Spawn->PickUpItem(First, Character));
			TestNull(TEXT("Inventory needs no actor"), Item->GetRepresentation());
			TestTrue(TEXT("Owner updated"), Item->GetHolderID() == Character->GetInstanceID());
			TestNull(TEXT("Wrong owner cannot drop"), Spawn->SpawnItem(Item, At, Other));
			TestNull(TEXT("Held item requires owner"), Spawn->SpawnItem(Item, At));
			auto* Second = Spawn->SpawnItem(Item, At, Character);
			if (TestNotNull(TEXT("Drop"), Second))
			{
				TestTrue(TEXT("Same GUID, count and instance"), Second != First && Second->GetItem() == Item &&
					Registry->FindItem(ID) == Item && Item->GetQuantity() == 4 && !Item->GetHolderID().IsValid());
				TestEqual(TEXT("No copy left in inventory"), Character->CountItems(Type), int64(0));
				TestTrue(TEXT("Ownership of drop"), Item->GetDropOwner() == Character->GetInstanceID());
				TestTrue(TEXT("Pick one"), Spawn->TakeUnits(Second, Other, 1, 4));
				TestTrue(TEXT("Remainder on map"), Second->GetItem()==Item && Item->GetQuantity()==3
					&& Other->CountItems(Type)==1 && ID == Item->GetInstanceID());
				TestFalse(TEXT("Stale selection"), Spawn->TakeUnits(Second, Other, 1, 4));
				Second->Destroy();
				TestNull(TEXT("Destroy removes only the representation"), Item->GetRepresentation());
				TestTrue(TEXT("Instance still registered"), Registry->FindItem(ID) == Item);
			}
		}
		auto* Foreign = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
		TestNull(TEXT("No foreign game instance"), Spawn->SpawnItem(Foreign->CreateItem(Type), At));
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDEntityCompositionTest, "FOLD.Entity.Composition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDEntityCompositionTest::RunTest(const FString& Parameters)
{
	FSoftClassPath Legacy(TEXT("/Script/FalloutOld.FOLDHumanoid"));
	Legacy.FixupCoreRedirects();
	TestTrue(TEXT("Redirect old placements"), Legacy.ResolveClass() == AFOLDCharacter::StaticClass());

	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	auto* GI = NewObject<UGameInstance>();
	World->SetGameInstance(GI);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};
	auto* Spawn = World->GetSubsystem<UFOLDEntitySpawnSubsystem>();
	if (!TestNotNull(TEXT("Spawn service"), Spawn)) return false;
	auto* Registry = NewObject<UFOLDEntitySubsystem>(GI);
	auto* Standard = Registry->ResolveCharacter(FGuid::NewGuid(), NewObject<UFOLDCharacterDefinition>());
	auto* Type = NewObject<UFOLDCharacterDefinition>();
	auto* Shape = NewObject<UFOLDCharacterBodyFragment>(Type);
	Shape->Radius = 24.f;
	Shape->HalfHeight = 32.f;
	Shape->MeshOffset = FVector(3, 0, 2);
	Shape->MeshRotation = FRotator::ZeroRotator;
	Type->Fragments.Add(Shape);
	auto* Small = Registry->ResolveCharacter(FGuid::NewGuid(), Type);
	auto* First = Spawn->SpawnCharacter(Standard, nullptr, FTransform::Identity);
	auto* Second = Spawn->SpawnCharacter(Small, nullptr, FTransform(FVector(300, 0, 0)));
	if (!TestTrue(TEXT("Both definitions spawn without a subclass"), First && Second)) return false;
	auto* Combat = World->GetSubsystem<UFOLDCombatSubsystem>();
	if (!TestNotNull(TEXT("Combat rules"), Combat)) return false;
	FVector Point;
	TestFalse(TEXT("No reachable floor"), Spawn->FindDropPoint(*First, Point));
	TestTrue(TEXT("Before combat"), Combat->CanAct(First));
	Combat->Encounter = NewObject<UFOLDEncounter>(Combat);
	Combat->Encounter->Order.Add(UFOLDEncounter::FParticipant{First,false});
	Combat->Encounter->Order.Add(UFOLDEncounter::FParticipant{Second,false});
	Combat->Encounter->Advance();
	TestTrue(TEXT("Turn assigned"), Combat->GetActive()==First);
	TestFalse(TEXT("Another turn blocks commands before approach"), Combat->CanAct(Second));
	Combat->Encounter->Advance();
	TestTrue(TEXT("Next participant"), Combat->GetActive()==Second);
	TestFalse(TEXT("Lost turn blocks completion"), Combat->CanAct(First));
	Combat->Encounter = nullptr;
	const auto& Give = GetDefault<UFOLDTargetSettings>()->Give;
	TestFalse(TEXT("Missing actor"), Give.Supports(nullptr));
	TestFalse(TEXT("Non-party actor"), Give.Supports(Second));
	TestTrue(TEXT("Shared representation class"), First->GetClass() == AFOLDCharacter::StaticClass()
		&& Second->GetClass() == First->GetClass());
	TestTrue(TEXT("Existing definitions keep original proportions"), First->GetCapsuleComponent()->GetUnscaledCapsuleRadius() == 40.f
		&& First->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() == 96.f
		&& First->GetMesh()->GetRelativeLocation().Equals(FVector(0, 0, -96)));
	TestTrue(TEXT("Fragment sizes the other capsule"), Second->GetCapsuleComponent()->GetUnscaledCapsuleRadius() == 24.f
		&& Second->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() == 32.f);
	TestTrue(TEXT("Model anchored at capsule bottom"), Second->GetMesh()->GetRelativeLocation().Equals(FVector(3, 0, -30))
		&& Second->GetMesh()->GetRelativeRotation().IsNearlyZero());
#if WITH_EDITOR
	FDataValidationContext Valid;
	TestTrue(TEXT("Valid geometry"), Type->IsDataValid(Valid) == EDataValidationResult::Valid);
	Type->Fragments.Add(NewObject<UFOLDCharacterBodyFragment>(Type));
	FDataValidationContext Extra;
	TestTrue(TEXT("Reject competing fragments"), Type->IsDataValid(Extra) == EDataValidationResult::Invalid);
	Type->Fragments.Pop();
#endif
	Shape->HalfHeight = 10.f;
	Second->Body->ApplyGeometry(*Shape);
	TestEqual(TEXT("Invalid geometry preserves the capsule"), Second->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), 32.f);
#if WITH_EDITOR
	FDataValidationContext Invalid;
	TestTrue(TEXT("Reject inverted dimensions"), Type->IsDataValid(Invalid) == EDataValidationResult::Invalid);
#endif
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDEntityCharacterTest, "FOLD.Entity.CharacterRebind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDEntityCharacterTest::RunTest(const FString& Parameters)
{
	UClass* Type = AFOLDCharacter::StaticClass();
	TestTrue(TEXT("Native character uses the engine AI controller"),
		Type->GetDefaultObject<AFOLDCharacter>()->AIControllerClass == AAIController::StaticClass());
	auto* GI = NewObject<UGameInstance>();
	auto* Registry = NewObject<UFOLDEntitySubsystem>(GI);
	auto* Character = Registry->ResolveCharacter(FGuid::NewGuid(), NewObject<UFOLDCharacterDefinition>());
	if (!TestNotNull(TEXT("Character instance"), Character)) return false;
	Character->Snapshot.Health = 12.f;
	Character->Snapshot.ActionPoints = 3.f;

	for (int32 Visit = 0; Visit < 2; ++Visit)
	{
		auto* World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("Test world"), World)) return false;
		World->SetGameInstance(GI);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		auto* Spawn = World->GetSubsystem<UFOLDEntitySpawnSubsystem>();
		auto* Avatar = Spawn ? Spawn->SpawnCharacter(Character, Type, FTransform::Identity) : nullptr;
		if (TestNotNull(TEXT("Bind character in world"), Avatar))
		{
			TestTrue(TEXT("Character and component reference the same instance"),
				IFOLDEntityProvider::Find(Avatar) == Character && Avatar->CharacterExtension->GetCharacterInstance() == Character);
			TestNull(TEXT("Reject duplicate avatar"), Spawn->SpawnCharacter(Character, Type, FTransform::Identity));
			Avatar->Destroy();
		}
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		TestNull(TEXT("Release old avatar"), Character->GetRepresentation());
	}
	TestTrue(TEXT("Preserve base values across bindings"),
		Character->Snapshot.Health == 12.f && Character->Snapshot.ActionPoints == 3.f);
	return true;
}
#endif
