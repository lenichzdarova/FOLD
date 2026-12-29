#include "FOLDRangeAssets.h"

#include "ActorFactories/ActorFactory.h"
#include "Builders/CubeBuilder.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDWorldSettings.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Misc/ScopeExit.h"
#include "World/FOLDWorldObjects.h"
#include "Travel/FOLDPartyArrival.h"
#include "Items/FOLDItem.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "NavMesh/NavMeshBoundsVolume.h"

namespace
{
	bool CheckRange(UWorld* World, const FOLDFoundation::FRangeCast& Characters, const UFOLDExperienceDefinition& Experience)
	{
		if (!World || !World->PersistentLevel) return false;
		const auto* Settings = Cast<AFOLDWorldSettings>(World->GetWorldSettings());
		if (!Settings || Settings->DefaultExperience.ToSoftObjectPath() != FSoftObjectPath(&Experience)) return false;
		bool bExit = Characters.Exit.IsEmpty();
		bool bEntrance = bExit;
		bool bTrader = !Characters.Trader;
		bool bCache = !Characters.Medicine;
		bool bGate = !Characters.Key;
		bool bKey = !Characters.Key;
		TSet<FGuid> Identities;
		TSet<FGameplayTag> Roles;
		bool bHero = false;
		bool bGuard = false;
		bool bMedic = false;
		bool bBounds = false;
		for (const auto& Entry : World->PersistentLevel->Actors)
		{
			if (!Entry) continue;
			const auto* Identity = Entry->FindComponentByClass<UFOLDIdentityComponent>();
			if (Identity)
			{
				const auto ID = Identity->GetID();
				const auto Role = Identity->GetTag();
				if (!ID.IsValid() || Identities.Contains(ID)) return false;
				Identities.Add(ID);
				if (Role.IsValid())
				{
					if (Roles.Contains(Role)) return false;
					Roles.Add(Role);
				}
			}
			if (Cast<ANavMeshBoundsVolume>(Entry)) bBounds = true;
			if (const auto* Zone = Cast<AFOLDPartyArrival>(Entry))
				bEntrance |= Zone->IDComponent->GetTag() == FOLDTags::Arrival && !Zone->CompanionOffsets.IsEmpty();
			if (const auto* Station = Cast<AFOLDStation>(Entry))
			{
				bExit |= !Characters.Exit.IsEmpty() && Station->Arrival == FOLDTags::Arrival
					&& Station->Destination.ToSoftObjectPath().GetLongPackageName() == Characters.Exit;
				bCache |= Station->Goods.ContainsByPredicate([&Characters](const FFOLDStoredGoods& Goods)
				{
					return Goods.Item == Characters.Medicine && Goods.Amount > 0;
				});
			}
			if (const auto* Pickup = Cast<AFOLDItemActor>(Entry)) bKey |= Pickup->ItemDefinition == Characters.Key;
			if (const auto* Gate = Cast<AFOLDGate>(Entry)) bGate |= Gate->Key == Characters.Key;
			const auto* Pawn = Cast<AFOLDCharacter>(Entry);
			if (!Pawn) continue;
			if (!Identity) return false;
			if (!Characters.Hero) continue;
			const auto Path = Pawn->Template.ToSoftObjectPath();
			bHero |= Path == FSoftObjectPath(Characters.Hero) && Identity->GetTag() == FOLDTags::Player;
			bGuard |= Path == FSoftObjectPath(Characters.Guard);
			bMedic |= Path == FSoftObjectPath(Characters.Medic);
			if (Characters.Trader) bTrader |= Path == FSoftObjectPath(Characters.Trader);
		}
		return Roles.Contains(FOLDTags::Player) == (Characters.Hero != nullptr)
			&& bExit && bEntrance && bTrader && bCache && bGate && bKey && bBounds
			&& (!Characters.Hero || (bHero && bGuard && bMedic));
	}

	bool AddProps(UWorld& World, UStaticMesh* Cube, const FOLDFoundation::FRangeCast& Spec)
	{
		auto Station = [&](const FVector& Position, const FVector& Scale, const TCHAR* Label)
		{
			auto* Object = World.SpawnActor<AFOLDStation>(Position, FRotator::ZeroRotator);
			if (!Object) return Object;
			Object->SetActorLabel(Label);
			Object->Model->SetStaticMesh(Cube);
			Object->Model->SetWorldScale3D(Scale);
			return Object;
		};
		auto* Exit = Station(Spec.Hero ? FVector(850, 0, 60) : FVector(-800, 0, 60), {0.6, 1.8, 1.2}, TEXT("Переход"));
		if (!Exit) return false;
		Exit->Destination = TSoftObjectPtr<UWorld>(FSoftObjectPath(Spec.Exit + TEXT(".") + FPackageName::GetLongPackageAssetName(Spec.Exit)));
		Exit->Arrival = FOLDTags::Arrival;
		Exit->Minutes = 30;
		auto* Entrance = World.SpawnActor<AFOLDPartyArrival>(FVector(Spec.Hero ? 650 : -600, 0, 98),
			FRotator(0, Spec.Hero ? 180 : 0, 0));
		if (!Entrance) return false;
		Entrance->ConfigureEntrance(Exit->Arrival);
		Entrance->CompanionOffsets = {{0, 120, 0}, {0, -120, 0}, {0, 240, 0}, {0, -240, 0}, {120, 0, 0}};
		auto* Crate = Station(Spec.Hero ? FVector(0, -250, 40) : FVector(0, 300, 40), {1, 1, 0.8}, TEXT("Ящик с лекарствами"));
		if (!Crate) return false;
		Crate->Goods.Add({Spec.Medicine, 1});
		if (!Spec.Hero) return true;
		Crate->OwnerFaction = FOLDTags::Settlers;
		auto* Rest = Station({-450, 200, 25}, {1.6, 0.5, 0.5}, TEXT("Скамья"));
		if (!Rest) return false;
		Rest->Minutes = 360;
		auto* Gate = World.SpawnActor<AFOLDGate>(FVector(350, 0, 95), FRotator::ZeroRotator);
		if (!Gate) return false;
		Gate->Panel->SetStaticMesh(Cube);
		Gate->Panel->SetRelativeScale3D(FVector(0.25, 3, 1.9));
		Gate->OpenOffset = FVector(150, 150, 0);
		Gate->Key = Spec.Key;
		Gate->BypassSkill = FGameplayTag::RequestGameplayTag(TEXT("Character.Skills.Miscellaneous.Lockpick"));
		Gate->Difficulty = 35;
		auto* Pickup = World.SpawnActor<AFOLDItemActor>(FVector(-350, -150, 15), FRotator::ZeroRotator);
		if (!Pickup) return false;
		Pickup->SetActorLabel(TEXT("Ключ от ворот"));
		Pickup->ItemDefinition = Spec.Key;
		Pickup->DisplayMesh->SetStaticMesh(Cube);
		Pickup->DisplayMesh->SetRelativeScale3D(FVector(0.45, 0.25, 0.3));
		return true;
	}

	bool BuildRange(UWorld& World, const FOLDFoundation::FRangeCast& Characters, UFOLDExperienceDefinition& Experience)
	{
		auto* Settings = Cast<AFOLDWorldSettings>(World.GetWorldSettings());
		if (!Settings) return false;
		Settings->DefaultExperience = &Experience;
		auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!Cube) return false;
		auto Block = [&](const FVector& Center, const FVector& Scale)
		{
			auto* Actor = World.SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator);
			if (!Actor) return false;
			auto* Component = Actor->GetStaticMeshComponent();
			Component->SetMobility(EComponentMobility::Movable);
			Component->SetStaticMesh(Cube);
			Component->SetWorldScale3D(Scale);
			Component->SetCollisionProfileName(TEXT("BlockAll"));
			Component->SetMobility(EComponentMobility::Static);
			return true;
		};
		if (!Block({0, 0, -50}, {24, 24, 1}) || !Block({350, -300, 75}, {1, 3, 1.5})
			|| !Block({350, 300, 75}, {1, 3, 1.5})) return false;
		if (!Characters.Exit.IsEmpty() && !AddProps(World, Cube, Characters)) return false;
		if (Characters.Trader && (!Block({350, -825, 75}, {1, 7.5, 1.5})
			|| !Block({350, 825, 75}, {1, 7.5, 1.5}))) return false;
		auto* Sun = World.SpawnActor<ADirectionalLight>(FVector(0, 0, 800), FRotator(-50, 30, 0));
		if (!Sun) return false;
		Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
		Sun->GetLightComponent()->SetIntensity(5.f);

		auto* Bounds = World.SpawnActor<ANavMeshBoundsVolume>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Bounds) return false;
		auto* Shape = NewObject<UCubeBuilder>(Bounds);
		Shape->X = 2400.f;
		Shape->Y = 2400.f;
		Shape->Z = 600.f;
		UActorFactory::CreateBrushForVolumeActor(Bounds, Shape);
		// CreateWorld allocates a navigation system without initializing it for the new world.
		// Initialize after the brush exists so Recast sees the bounds on its first build.
		FNavigationSystem::AddNavigationSystemToWorld(World, FNavigationSystemRunMode::EditorMode);
		auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
		if (!Navigation) return false;
		// Editor initialization starts the first rebuild when automatic updates are enabled.
		// Wait for that work instead of requesting another build during the async load lock.
		if (!Navigation->GetIsAutoUpdateEnabled()) Navigation->Build();
		auto* NavData = Navigation->GetDefaultNavDataInstance(FNavigationSystem::DontCreate);
		if (!NavData) return false;
		NavData->EnsureBuildCompletion();
		FNavLocation Projected;
		if (!Navigation->ProjectPointToNavigation(FVector::ZeroVector, Projected, FVector(50, 50, 150),
			static_cast<const FNavAgentProperties*>(nullptr), FSharedConstNavQueryFilter())) return false;

		auto Place = [&](UFOLDCharacterDefinition* Type, FVector Position, float Yaw, FGameplayTag Role)
		{
			auto* Pawn = World.SpawnActor<AFOLDCharacter>(Position, FRotator(0, Yaw, 0));
			if (!Pawn) return false;
			Pawn->ConfigurePlacement(*Type, Role);
			Pawn->SetActorLabel(Type->Name.ToString());
			return true;
		};
		if (!Characters.Hero) return true;
		if (Characters.Trader && !Place(Characters.Trader, {-350, -400, 98}, 60, {})) return false;
		return Place(Characters.Hero, {-200, 0, 98}, 0, FOLDTags::Player)
			&& Place(Characters.Guard, {200, 0, 98}, 180, {})
			&& Place(Characters.Medic, {-200, 300, 98}, -90, {});
	}
}

bool FOLDFoundation::PrepareRangeMap(EMode Mode, const FRangeCast& Characters, UFOLDExperienceDefinition& Experience,
	FString& Error)
{
	const FString PackageName = Characters.Map;
	const FString Name = FPackageName::GetLongPackageAssetName(PackageName);
	if (FPackageName::DoesPackageExist(PackageName))
	{
		auto* Existing = LoadObject<UWorld>(nullptr, *(PackageName + TEXT(".") + Name));
		if (CheckRange(Existing, Characters, Experience)) return true;
		Error = FString::Printf(TEXT("Check the experience, navigation bounds and placed objects on %s"), *PackageName);
		return false;
	}
	const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetMapPackageExtension());
	if (Mode == EMode::ValidateOnly || FindPackage(nullptr, *PackageName) || IFileManager::Get().FileExists(*Filename))
	{
		Error = FString::Printf(TEXT("Missing or unsaved map %s"), *PackageName);
		return false;
	}
	auto* Package = CreatePackage(*PackageName);
	Package->FullyLoad();
	Package->SetPackageFlags(PKG_ContainsMap);
	TStrongObjectPtr<UWorld> World(UWorld::CreateWorld(EWorldType::Editor, false, FName(*Name), Package, false));
	if (!World.IsValid() || !World->PersistentLevel)
	{
		Error = FString::Printf(TEXT("Cannot create world for %s"), *PackageName);
		return false;
	}

	// ULevel serializes its URL. Keep the identity of this level independent of the startup map.
	World->PersistentLevel->URL.Map = PackageName;

	// TopLevelFlags selects objects to save. CreateWorld does not assign the map asset flags.
	const EObjectFlags AssetFlags = RF_Public | RF_Standalone;
	World->ClearFlags(RF_Transient);
	World->SetFlags(AssetFlags);
	bool bSaved = false;
	ON_SCOPE_EXIT {
		// The generator owns this editor world even after the map has been saved and registered.
		World->ClearFlags(bSaved ? RF_Standalone : AssetFlags);
		World->DestroyWorld(false);
	};

	if (!BuildRange(*World.Get(), Characters, Experience) || !CheckRange(World.Get(), Characters, Experience))
	{
		Error = FString::Printf(TEXT("Failed to prepare %s. Check FOLDWorldSettings, mannequin placements and navigation"), *PackageName);
		return false;
	}
	if (World->GetOuter() != Package || World->HasAnyFlags(RF_Transient) || !World->HasAllFlags(AssetFlags))
	{
		Error = FString::Printf(TEXT("Cannot save %s. Expected a persistent world in this package, got %s (flags 0x%08x)"),
			*PackageName, *World->GetPathName(), static_cast<uint32>(World->GetFlags()));
		return false;
	}
	FSavePackageArgs Args;
	Args.TopLevelFlags = AssetFlags;
	bSaved = UPackage::SavePackage(Package, World.Get(), *Filename, Args);
	if (!bSaved)
	{
		Error = FString::Printf(TEXT("Cannot save %s"), *PackageName);
		return false;
	}
	FAssetRegistryModule::AssetCreated(World.Get());
	return true;
}
