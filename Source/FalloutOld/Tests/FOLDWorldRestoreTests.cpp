#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SceneComponent.h"
#include "Core/FOLDActorRefSubsystem.h"
#include "Core/FOLDActorsDataStorage.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDWorldRestore.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "Mechanics/Interaction/InteractableActorComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Navigation/GridActor.h"
#include "SaveGame/Serializer.h"
#include "SaveGame/WorldPreset.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDWorldRestoreTest, "FOLD.Save.WorldRestore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDWorldRestoreTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	auto* Roles = World->GetSubsystem<UFOLDActorRefSubsystem>();
	if (!TestNotNull(TEXT("World role registry"), Roles)) return false;

	auto Place = [World](uint32 Number, FGameplayTag Tag) -> UFOLDIdentityComponent*
	{
		auto* Actor = World->SpawnActor<AGridActor>();
		if (!Actor) return nullptr;
		Actor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		auto* Identity = NewObject<UFOLDIdentityComponent>(Actor, TEXT("TestIdentity"));
		Actor->AddInstanceComponent(Identity);
		Identity->SetID(FGuid(1, 0, 0, Number));
		Identity->Tag = Tag;
		Identity->RegisterComponent();
		return Identity;
	};
	auto* First = Place(1, FOLDTags::Inspect);
	auto* Second = Place(2, FOLDTags::Inspect);
	auto* Extra = Place(3, FOLDTags::Use);
	if (!First || !Second || !Extra) return false;

	auto* Storage = NewObject<UFOLDActorsDataStorage>(NewObject<UGameInstance>());
	TMap<FGuid, TWeakObjectPtr<AActor>> Actors;
	Actors.Add(First->GetID(), First->GetOwner());
	Actors.Add(Second->GetID(), Second->GetOwner());
	if (!TestTrue(TEXT("Capture two actors"), Storage->StoreActors(Actors))) return false;

	FWorldPreset Location;
	Location.GameplayActorsID.Add(First->GetID());
	Location.GameplayActorsID.Add(Second->GetID());
	const FGuid SpawningID(1, 0, 0, 4);
	Location.GameplayActorsID.Add(SpawningID);
	First->Tag = FGameplayTag();
	Second->Tag = FOLDTags::OpenDoor;
	TestTrue(TEXT("Existing role"), Roles->RegisterActor(*Second));
	const FVector Original(90., 20., 10.);
	First->GetOwner()->SetActorLocation(Original);

	auto FindSpawn = [World, SpawningID]() -> AActor*
	{
		for (FActorIterator It(World); It; ++It)
		{
			const auto* Identity = It->FindComponentByClass<UFOLDIdentityComponent>();
			if (Identity && Identity->GetID() == SpawningID) return *It;
		}
		return nullptr;
	};
	FString Error;
	auto Restore = [&]() { return FFOLDWorldRestore::Apply(*World, &Location, {}, *Storage, Error); };
	auto CheckUnchanged = [&]()
	{
		TestTrue(TEXT("Original transform"), First->GetOwner()->GetActorLocation().Equals(Original));
		TestFalse(TEXT("Default property restored"), First->GetTag().IsValid());
		TestTrue(TEXT("Existing property restored"), Second->GetTag() == FOLDTags::OpenDoor);
		TestTrue(TEXT("Existing role retained"), Roles->GetActorByTag(FOLDTags::OpenDoor) == Second->GetOwner());
		TestNull(TEXT("No new roles published"), Roles->GetActorByTag(FOLDTags::Inspect));
		TestTrue(TEXT("Obsolete actor retained"), IsValid(Extra) && IsValid(Extra->GetOwner()));
		TestNull(TEXT("Temporary actor discarded"), FindSpawn());
		TestNull(TEXT("Runtime component discarded"), First->GetOwner()->FindComponentByClass<UInteractableActorComponent>());
	};

	TestFalse(TEXT("Missing last record fails planning"), Restore());
	CheckUnchanged();

	// A previously absent actor also needs a runtime identity after spawning.
	const auto OriginalRecord = Storage->GetActorData(First->GetID());
	auto& Last = Storage->ActorsSerializedData.Add(SpawningID, OriginalRecord);
	auto& Dynamic = Storage->ActorsSerializedData[First->GetID()].Components.AddDefaulted_GetRef();
	Dynamic.ComponentName = TEXT("RuntimeInteraction");
	Dynamic.ComponentSubtype = UInteractableActorComponent::StaticClass();
	Dynamic.bRuntimeComponent = true;
	if (!Serializer::SerializeObject(NewObject<UInteractableActorComponent>(), Dynamic.SerializedData)) return false;

	auto& LastBytes = Last.Components.Last().SerializedData;
	LastBytes.Add(42);
	TestFalse(TEXT("Trailing bytes on final component reject the whole restore"), Restore());
	TestTrue(TEXT("Archive error"), Error.Contains(TEXT("snapshot bytes")));
	CheckUnchanged();

	LastBytes.Pop();
	TestFalse(TEXT("Duplicate role after all actor writes"), Restore());
	TestTrue(TEXT("Role error"), Error.Contains(TEXT("Duplicate world role")));
	CheckUnchanged();

	// Replace the conflicting records and retry immediately, without GC or map reload.
	Second->Tag = FOLDTags::CloseDoor;
	Actors.Remove(First->GetID());
	if (!TestTrue(TEXT("Capture corrected second actor"), Storage->StoreActors(Actors))) return false;
	Second->Tag = FOLDTags::OpenDoor;
	TMap<FGuid, TWeakObjectPtr<AActor>> Third;
	Third.Add(Extra->GetID(), Extra->GetOwner());
	if (!TestTrue(TEXT("Capture unique role for spawned actor"), Storage->StoreActors(Third))) return false;
	Storage->ActorsSerializedData[SpawningID] = Storage->GetActorData(Extra->GetID());

	if (!TestTrue(TEXT("Retry commits"), Restore())) return false;
	TestTrue(TEXT("Error cleared"), Error.IsEmpty());
	TestTrue(TEXT("Position restored"), First->GetOwner()->GetActorLocation().IsNearlyZero());
	TestNotNull(TEXT("Runtime component installed on retry"), First->GetOwner()->FindComponentByClass<UInteractableActorComponent>());
	TestTrue(TEXT("Existing actor retained"), Roles->GetActorByTag(FOLDTags::Inspect) == First->GetOwner());
	TestNull(TEXT("Old role removed"), Roles->GetActorByTag(FOLDTags::OpenDoor));
	TestTrue(TEXT("New role installed"), Roles->GetActorByTag(FOLDTags::CloseDoor) == Second->GetOwner());
	TestTrue(TEXT("Spawn published"), FindSpawn() && Roles->GetActorByTag(FOLDTags::Use) == FindSpawn());
	TestFalse(TEXT("Obsolete actor retired only on success"), IsValid(Extra) && IsValid(Extra->GetOwner()));
	return true;
}

#endif
