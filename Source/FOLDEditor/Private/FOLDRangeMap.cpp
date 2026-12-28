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
#include "GameplayActors/FOLDHumanoid.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"

namespace
{
	bool CheckRange(UWorld* World, const FOLDFoundation::FRangeCast& Characters, const UFOLDExperienceDefinition& Experience)
	{
		if (!World || !World->PersistentLevel) return false;
		const auto* Settings = Cast<AFOLDWorldSettings>(World->GetWorldSettings());
		if (!Settings || Settings->DefaultExperience.ToSoftObjectPath() != FSoftObjectPath(&Experience)) return false;
		bool bHero = false;
		bool bGuard = false;
		bool bMedic = false;
		bool bBounds = false;
		for (const auto& Entry : World->PersistentLevel->Actors)
		{
			if (Cast<ANavMeshBoundsVolume>(Entry)) bBounds = true;
			const auto* Pawn = Cast<AFOLDHumanoid>(Entry);
			if (!Pawn) continue;
			const auto* Identity = Pawn->FindComponentByClass<UFOLDIdentityComponent>();
			if (!Identity) return false;
			const auto Path = Pawn->Template.ToSoftObjectPath();
			bHero |= Path == FSoftObjectPath(Characters.Hero) && Identity->GetTag() == FOLDTags::Player;
			bGuard |= Path == FSoftObjectPath(Characters.Guard);
			bMedic |= Path == FSoftObjectPath(Characters.Medic);
		}
		return bHero && bGuard && bMedic && bBounds;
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
		if (!World.GetNavigationSystem())
			FNavigationSystem::AddNavigationSystemToWorld(World, FNavigationSystemRunMode::EditorMode);
		auto* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
		if (!Navigation) return false;
		Navigation->OnNavigationBoundsUpdated(Bounds);
		Navigation->Build();
		FNavLocation Projected;
		if (!Navigation->ProjectPointToNavigation(FVector::ZeroVector, Projected, FVector(50, 50, 150),
			static_cast<const FNavAgentProperties*>(nullptr), FSharedConstNavQueryFilter())) return false;

		auto Place = [&](UFOLDCharacterDefinition* Type, FVector Position, float Yaw, FGameplayTag Role)
		{
			auto* Pawn = World.SpawnActor<AFOLDHumanoid>(Position, FRotator(0, Yaw, 0));
			if (!Pawn) return false;
			Pawn->ConfigurePlacement(*Type, Role);
			Pawn->SetActorLabel(Type->Name.ToString());
			return true;
		};
		return Place(Characters.Hero, {-200, 0, 98}, 0, FOLDTags::Player)
			&& Place(Characters.Guard, {200, 0, 98}, 180, {})
			&& Place(Characters.Medic, {-200, 300, 98}, -90, {});
	}
}

bool FOLDFoundation::PrepareRangeMap(EMode Mode, const FRangeCast& Characters, UFOLDExperienceDefinition& Experience,
	FString& Error)
{
	const FString PackageName(SandboxMap);
	const FString Name = FPackageName::GetLongPackageAssetName(PackageName);
	if (FPackageName::DoesPackageExist(PackageName))
	{
		auto* Existing = LoadObject<UWorld>(nullptr, *(PackageName + TEXT(".") + Name));
		if (CheckRange(Existing, Characters, Experience)) return true;
		Error = TEXT("L_FOLDRange needs its experience, navigation bounds and three character templates");
		return false;
	}
	const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetMapPackageExtension());
	if (Mode == EMode::ValidateOnly || FindPackage(nullptr, *PackageName) || IFileManager::Get().FileExists(*Filename))
	{
		Error = TEXT("Missing or unsaved L_FOLDRange");
		return false;
	}
	auto* Package = CreatePackage(*PackageName);
	Package->FullyLoad();
	Package->SetPackageFlags(PKG_ContainsMap);
	TStrongObjectPtr<UWorld> World(UWorld::CreateWorld(EWorldType::Editor, false, FName(*Name), Package, false));
	if (!World.IsValid() || !BuildRange(*World.Get(), Characters, Experience) || !CheckRange(World.Get(), Characters, Experience))
	{
		Error = TEXT("Failed to prepare L_FOLDRange. Check FOLDWorldSettings, mannequin placements and navigation");
		return false;
	}
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	if (!UPackage::SavePackage(Package, World.Get(), *Filename, Args))
	{
		Error = TEXT("Cannot save L_FOLDRange");
		return false;
	}
	FAssetRegistryModule::AssetCreated(World.Get());
	return true;
}
