#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Character/FOLDCharacterInstance.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Entities/FOLDEntityExtensionComponent.h"
#include "Entities/FOLDEntitySpawnSubsystem.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "Misc/AutomationTest.h"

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
			TestTrue(TEXT("Pick up"), Spawn->PickUpItem(First, Character));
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
				Second->Destroy();
				TestNull(TEXT("Destroy removes only the representation"), Item->GetRepresentation());
				TestTrue(TEXT("Instance still registered"), Registry->FindItem(ID) == Item);
			}
		}
		auto* Foreign = NewObject<UFOLDEntitySubsystem>(NewObject<UGameInstance>());
		TestNull(TEXT("No foreign game instance"), Spawn->SpawnItem(Foreign->CreateItem(Type), At));
	}
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDEntityCharacterTest, "FOLD.Entity.CharacterRebind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDEntityCharacterTest::RunTest(const FString& Parameters)
{
	UClass* Type = LoadClass<AFOLDCharacter>(nullptr, TEXT("/Game/Blueprints/BP_DefaultCharacter.BP_DefaultCharacter_C"));
	if (!TestNotNull(TEXT("Character Blueprint"), Type)) return false;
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
		auto* Spawn = World->GetSubsystem<UFOLDEntitySpawnSubsystem>();
		auto* Avatar = Spawn ? Spawn->SpawnCharacter(Character, Type, FTransform::Identity) : nullptr;
		if (TestNotNull(TEXT("Bind character in world"), Avatar))
		{
			TestTrue(TEXT("Character and component reference the same instance"),
				IFOLDEntityProvider::Find(Avatar) == Character && Avatar->CharacterExtension->GetCharacterInstance() == Character);
			TestNull(TEXT("Reject duplicate avatar"), Spawn->SpawnCharacter(Character, Type, FTransform::Identity));
			Avatar->Destroy();
		}
		World->DestroyWorld(false);
		TestNull(TEXT("Release old avatar"), Character->GetRepresentation());
	}
	TestTrue(TEXT("Preserve base values across bindings"),
		Character->Snapshot.Health == 12.f && Character->Snapshot.ActionPoints == 3.f);
	return true;
}
#endif
