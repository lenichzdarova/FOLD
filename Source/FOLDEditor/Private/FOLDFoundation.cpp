#include "FOLDFoundation.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/FOLDAssetManager.h"
#include "Core/FOLDGameData.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/World.h"
#include "GameMapsSettings.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityInteract.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityMove.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PlayerController/PlayerControllerConfig.h"
#include "UI/FOLDHUDLayout.h"
#include "UI/FOLDNoticeWidget.h"
#include "UI/FOLDStartMenu.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtrTemplates.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
	// These are seed locations only. Gameplay resolves references through GameData.
	constexpr TCHAR ProjectPackage[] = TEXT("/Game/Core/DA_FOLDGameData");
	constexpr TCHAR ControlsPath[] = TEXT("/Game/Data/DA_ControllerConfig.DA_ControllerConfig");
	constexpr TCHAR PlayerPackage[] = TEXT("/Game/Characters/Definitions/DA_Player");
	constexpr TCHAR AbilitiesPackage[] = TEXT("/Game/Characters/AbilitySets/AS_CharacterBase");

	struct FScenario
	{
		const TCHAR* Package;
		bool bGameplay;
		EFOLDPlayMode InitialMode;
	};

	constexpr FScenario Scenarios[] = {
		{TEXT("/Game/Core/Experiences/EXP_Default"), true, EFOLDPlayMode::Exploration},
		{TEXT("/Game/Core/Experiences/EXP_TestGameplay"), true, EFOLDPlayMode::Exploration},
		{TEXT("/Game/Core/Experiences/EXP_TestCombat"), true, EFOLDPlayMode::Combat},
		{TEXT("/Game/Core/Experiences/EXP_MainMenu"), false, EFOLDPlayMode::Exploration}
	};

	// Keep dependencies alive across package saves. Never replace existing or unsaved content.
	class FAssetSetup
	{
	public:
		FAssetSetup(FOLDFoundation::EMode InMode, FString& OutError) : Mode(InMode), Error(OutError) {}

		template<typename T, typename TInitialize>
		T* Resolve(const FString& PackageName, TInitialize Initialize)
		{
			const FString AssetName = FPackageName::GetLongPackageAssetName(PackageName);
			const FString ObjectPath = PackageName + TEXT(".") + AssetName;
			if (FPackageName::DoesPackageExist(PackageName))
			{
				auto* Existing = LoadObject<T>(nullptr, *ObjectPath);
				if (!Existing || Existing->GetPathName() != ObjectPath)
				{
					Error = FString::Printf(TEXT("Expected %s at %s. Check asset type and redirectors."),
						*T::StaticClass()->GetName(), *ObjectPath);
					return nullptr;
				}
				Assets.Emplace(Existing);
				return Existing;
			}
			if (Mode == FOLDFoundation::EMode::ValidateOnly || FindPackage(nullptr, *PackageName))
			{
				Error = FString::Printf(TEXT("Missing or unsaved package %s"), *PackageName);
				return nullptr;
			}

			const FString Filename = FPackageName::LongPackageNameToFilename(PackageName,
				FPackageName::GetAssetPackageExtension());
			if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true)
				|| IFileManager::Get().FileExists(*Filename))
			{
				Error = FString::Printf(TEXT("Cannot safely create %s"), *Filename);
				return nullptr;
			}
			UPackage* Package = CreatePackage(*PackageName);
			Package->FullyLoad();
			T* Asset = NewObject<T>(Package, FName(*AssetName), RF_Public | RF_Standalone | RF_Transactional);
			Assets.Emplace(Asset);
			if (!Initialize(*Asset))
			{
				Asset->ClearFlags(RF_Public | RF_Standalone);
				Asset->MarkAsGarbage();
				return nullptr;
			}
			FSavePackageArgs Args;
			Args.TopLevelFlags = RF_Public | RF_Standalone;
			if (!UPackage::SavePackage(Package, Asset, *Filename, Args))
			{
				Asset->ClearFlags(RF_Public | RF_Standalone);
				Asset->MarkAsGarbage();
				Error = FString::Printf(TEXT("Failed to save %s"), *Filename);
				return nullptr;
			}
			FAssetRegistryModule::AssetCreated(Asset);
			return Asset;
		}

	private:
		FOLDFoundation::EMode Mode;
		FString& Error;
		TArray<TStrongObjectPtr<UObject>> Assets;
	};

	bool ValidateScenario(const UFOLDExperienceDefinition& Experience, const FScenario& Spec, FString& Error)
	{
		if (!Experience.ValidateConfiguration(Error)) return false;
		if (Experience.bUseCampaign != Spec.bGameplay || Experience.bEnablePlayerControls != Spec.bGameplay
			|| Experience.InitialMode != Spec.InitialMode)
		{
			Error = FString::Printf(TEXT("Unexpected campaign, controls or play mode in %s"), Spec.Package);
			return false;
		}
		if (!Spec.bGameplay)
		{
			if (Experience.InitialMenu) return true;
			Error = TEXT("The front end requires an initial menu");
			return false;
		}

		const auto* Controller = Experience.ControllerConfig.Get();
		if (!Controller || !Controller->IsUsable() || !Controller->InputConfig->FindToggleCombatAction())
		{
			Error = FString::Printf(TEXT("Missing controller or combat binding in %s"), Spec.Package);
			return false;
		}
		for (FGameplayTag Key : {FOLDTags::InputCursorAction.GetTag(), FOLDTags::InputCursorContext.GetTag(),
			FOLDTags::InputCancel.GetTag(), FOLDTags::InputCameraMove.GetTag(), FOLDTags::InputCameraRotate.GetTag()})
		{
			if (!Controller->InputConfig->InputActions.FindRef(Key))
			{
				Error = FString::Printf(TEXT("Missing %s in %s"), *Key.ToString(), Spec.Package);
				return false;
			}
		}

		FFOLDProgression Initial;
		if (!Experience.DefaultPlayerDefinition || !Experience.DefaultPlayerDefinition->BuildProgression(Initial))
		{
			Error = FString::Printf(TEXT("Missing or invalid player definition in %s"), Spec.Package);
			return false;
		}
		bool bMove = false;
		bool bInteract = false;
		for (const auto& Set : Experience.CharacterAbilitySets)
		{
			for (const auto& Ability : Set->Abilities)
			{
				bMove |= Ability->IsChildOf(UFOLDGameplayAbilityMove::StaticClass());
				bInteract |= Ability->IsChildOf(UFOLDGameplayAbilityInteract::StaticClass());
			}
		}
		if (bMove && bInteract) return true;
		Error = FString::Printf(TEXT("Movement and interaction must be granted by %s"), Spec.Package);
		return false;
	}
}

bool FOLDFoundation::NeedsSetup()
{
	const auto* Manager = Cast<UFOLDAssetManager>(UAssetManager::GetIfInitialized());
	return Manager && Manager->GetGameDataAsset().ToSoftObjectPath().GetLongPackageName() == ProjectPackage
		&& !FPackageName::DoesPackageExist(ProjectPackage);
}

bool FOLDFoundation::Run(EMode Mode, FString& Error)
{
	Error.Reset();
	const auto* Manager = Cast<UFOLDAssetManager>(UAssetManager::GetIfInitialized());
	const FString EntryMap = FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap());
	if (!Manager || Manager->GetGameDataAsset().ToSoftObjectPath().GetLongPackageName() != ProjectPackage)
	{
		Error = TEXT("Check the configured FOLDAssetManager and GameDataAsset");
		return false;
	}
	if (!FPackageName::DoesPackageExist(EntryMap))
	{
		Error = FString::Printf(TEXT("Missing game default map %s"), *EntryMap);
		return false;
	}
	FAssetSetup Setup(Mode, Error);
	auto* Abilities = Setup.Resolve<UFOLDAbilitySet>(AbilitiesPackage, [](UFOLDAbilitySet& Set)
	{
		Set.Abilities.Add(UFOLDGameplayAbilityMove::StaticClass());
		Set.Abilities.Add(UFOLDGameplayAbilityInteract::StaticClass());
		return true;
	});
	if (!Abilities || !Abilities->ValidateConfiguration(Error)) return false;

	auto* Player = Setup.Resolve<UFOLDCharacterDefinition>(PlayerPackage, [](UFOLDCharacterDefinition& Definition)
	{
		Definition.Name = NSLOCTEXT("FOLD", "PlayerName", "Герой");
		return true;
	});
	if (!Player) return false;

	UFOLDExperienceDefinition* Default = nullptr;
	for (const auto& Spec : Scenarios)
	{
		auto* Experience = Setup.Resolve<UFOLDExperienceDefinition>(Spec.Package, [&](UFOLDExperienceDefinition& Asset)
		{
			Asset.InitialMode = Spec.InitialMode;
			Asset.bEnablePlayerControls = Spec.bGameplay;
			Asset.bUseCampaign = Spec.bGameplay;
			Asset.HUDLayout = UFOLDHUDLayout::StaticClass();
			if (Spec.bGameplay)
			{
				Asset.ControllerConfig = LoadObject<UPlayerControllerConfig>(nullptr, ControlsPath);
				Asset.DefaultPlayerDefinition = Player;
				Asset.CharacterAbilitySets.Add(Abilities);
				auto& Notices = Asset.HUDWidgets.AddDefaulted_GetRef();
				Notices.Point = FOLDTags::HUDNotices;
				Notices.Widget = UFOLDNoticeWidget::StaticClass();
			}
			else
			{
				Asset.InitialMenu = UFOLDStartMenu::StaticClass();
			}
			return ValidateScenario(Asset, Spec, Error);
		});
		if (!Experience || !ValidateScenario(*Experience, Spec, Error)) return false;
		if (!Default) Default = Experience;
	}

	// Publish the root last. A failed install can resume without changing authored assets.
	auto* Data = Setup.Resolve<UFOLDGameData>(ProjectPackage, [&](UFOLDGameData& Asset)
	{
		Asset.DefaultExperience = Default;
		Asset.NewGameMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(EntryMap + TEXT(".")
			+ FPackageName::GetLongPackageAssetName(EntryMap)));
		return Asset.ValidateConfiguration(Error);
	});
	if (!Data || !Data->ValidateConfiguration(Error)) return false;
	if (Manager->GetGameDataAsset().ToSoftObjectPath() != FSoftObjectPath(Data)
		|| !FPackageName::DoesPackageExist(Data->NewGameMap.ToSoftObjectPath().GetLongPackageName()))
	{
		Error = TEXT("Check the GameData path and NewGameMap");
		return false;
	}
	auto CheckBinding = [&](const TSoftObjectPtr<UFOLDExperienceDefinition>& Ref)
	{
		const auto* Asset = Ref.LoadSynchronous();
		if (!Asset)
		{
			Error = FString::Printf(TEXT("Cannot load experience %s"), *Ref.ToString());
			return false;
		}
		return Asset->ValidateConfiguration(Error);
	};
	if (!CheckBinding(Data->DefaultExperience)) return false;
	for (const auto& Pair : Data->MapExperiences)
	{
		if (!FPackageName::DoesPackageExist(Pair.Key.ToString()))
		{
			Error = FString::Printf(TEXT("Missing map %s"), *Pair.Key.ToString());
			return false;
		}
		if (!CheckBinding(Pair.Value)) return false;
	}
	TSoftObjectPtr<UFOLDExperienceDefinition> Selected;
	const FName NewGamePackage(*Data->NewGameMap.ToSoftObjectPath().GetLongPackageName());
	if (!Manager->SelectExperience(*Data, NewGamePackage, FString(), Selected, Error)) return false;
	const auto* Gameplay = Selected.LoadSynchronous();
	if (!Gameplay || !Gameplay->bUseCampaign || !Gameplay->bEnablePlayerControls)
	{
		Error = TEXT("NewGameMap must select a playable campaign experience");
		return false;
	}
	return true;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDFoundationAssetsTest, "FOLD.Experience.Foundation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDFoundationAssetsTest::RunTest(const FString& Parameters)
{
	FString Error;
	if (!FOLDFoundation::Run(FOLDFoundation::EMode::ValidateOnly, Error))
	{
		AddError(Error);
		return false;
	}
	const auto* Manager = CastChecked<UFOLDAssetManager>(UAssetManager::GetIfInitialized());
	const auto* Data = Manager->GetGameDataAsset().LoadSynchronous();
	if (!TestNotNull(TEXT("Installed project data"), Data)) return false;

	const TSoftObjectPtr<UFOLDExperienceDefinition> WorldOverride(
		FSoftObjectPath(TEXT("/Game/Other/WorldOverride.WorldOverride")));
	for (const auto& Spec : Scenarios)
	{
		const FString Name = FPackageName::GetLongPackageAssetName(Spec.Package);
		TSoftObjectPtr<UFOLDExperienceDefinition> Selected;
		const bool bSelected = Manager->SelectExperience(*Data, NAME_None, FString(TEXT("?Experience=")) + Name,
			Selected, Error, WorldOverride);
		TestTrue(*FString::Printf(TEXT("Registered URL override %s wins over World Settings"), *Name),
			bSelected && Selected.ToSoftObjectPath().GetLongPackageName() == Spec.Package);
	}
	return true;
}
#endif
