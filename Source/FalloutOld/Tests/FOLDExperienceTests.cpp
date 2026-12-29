#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/SceneComponent.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDAssetManager.h"
#include "Core/FOLDCampaignSubsystem.h"
#include "Core/FOLDGameData.h"
#include "Core/FOLDGameMode.h"
#include "Core/FOLDGameState.h"
#include "Core/Misc/FOLDParty.h"
#include "Engine/GameInstance.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbility.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityInteract.h"
#include "PlayerController/FOLDPlayerInputHandler.h"
#include "PlayerController/PlayerControllerConfig.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityMove.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "Core/FOLDActorsDataStorage.h"
#include "Engine/World.h"
#include "GameMapsSettings.h"
#include "Misc/PackageName.h"
#include "Core/FOLDWorldSettings.h"
#include "Misc/ConfigCacheIni.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Misc/AutomationTest.h"
#include "UI/FOLDMenuScreen.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDExperienceDefaultsTest, "FOLD.Experience.Defaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDExperienceDefaultsTest::RunTest(const FString& Parameters)
{
	const auto* Assets = Cast<UFOLDAssetManager>(UAssetManager::GetIfInitialized());
	if (!TestNotNull(TEXT("Configured asset manager"), Assets)) return false;
	FString Error;
	// The automation fixture may load project data synchronously. Runtime loading is tested separately.
	const auto& Reference = Assets->GetGameDataAsset();
	const auto* Project = Reference.LoadSynchronous();
	if (!TestNotNull(TEXT("Run FOLDFoundation to install GameData"), Project)) return false;
	if (!TestTrue(TEXT("Valid game data"), Project->ValidateConfiguration(Error))) return false;
	TSoftObjectPtr<UFOLDExperienceDefinition> Selected;
	const FString Map = FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap());
	if (!TestTrue(TEXT("Select startup"), Assets->SelectExperience(*Project, FName(*Map),
		FString(), Selected, Error))) return false;
	const auto* Startup = Selected.LoadSynchronous();
	if (!TestNotNull(TEXT("Startup map has an experience"), Startup)) return false;
	TestTrue(TEXT("Startup configuration is valid"), Startup->ValidateConfiguration(Error));
	TestTrue(TEXT("Default map opens a menu without a campaign or gameplay input"),
		FPackageName::DoesPackageExist(Map) && Startup->InitialMenu && !Startup->bUseCampaign && !Startup->bEnablePlayerControls);
	const FString CampaignMap = Project->NewGameMap.ToSoftObjectPath().GetLongPackageName();
	TestTrue(TEXT("New game leads to a separate installed map"), CampaignMap != Map && FPackageName::DoesPackageExist(CampaignMap));
	if (!TestTrue(TEXT("Select new game"), Assets->SelectExperience(*Project, FName(*CampaignMap),
		FString(), Selected, Error))) return false;
	const auto* Gameplay = Selected.LoadSynchronous();
	TestTrue(TEXT("New game enables the campaign and controls"),
		Gameplay && Gameplay->bUseCampaign && Gameplay->bEnablePlayerControls);

	FString SettingsClass;
	GConfig->GetString(TEXT("/Script/Engine.Engine"), TEXT("WorldSettingsClassName"), SettingsClass, GEngineIni);
	TestEqual(TEXT("New levels support experience selection"), SettingsClass, AFOLDWorldSettings::StaticClass()->GetPathName());
	UClass* ModeClass = LoadClass<AFOLDGameMode>(nullptr, *UGameMapsSettings::GetGlobalDefaultGameMode());
	if (!TestNotNull(TEXT("Project GameMode"), ModeClass)) return false;
	const auto* Mode = ModeClass->GetDefaultObject<AFOLDGameMode>();
	UClass* StateClass = Mode->GameStateClass.Get();
	if (!TestTrue(TEXT("GameMode uses the FOLD GameState"), StateClass && StateClass->IsChildOf(AFOLDGameState::StaticClass())))
		return false;
	return TestNotNull(TEXT("GameState owns the manager"), StateClass->GetDefaultObject<AFOLDGameState>()->ExperienceManager.Get());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDExperienceSelectionTest, "FOLD.Experience.Selection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDExperienceSelectionTest::RunTest(const FString& Parameters)
{
	const auto* Assets = Cast<UFOLDAssetManager>(UAssetManager::GetIfInitialized());
	if (!TestNotNull(TEXT("Asset manager"), Assets)) return false;
	auto* Data = NewObject<UFOLDGameData>();
	const FName Map(TEXT("/Game/Maps/Override"));
	FString Error;
	TSoftObjectPtr<UFOLDExperienceDefinition> Selected;
	TestTrue(TEXT("Native scenario when unconfigured"),
		Assets->SelectExperience(*Data, Map, FString(), Selected, Error) && Selected.IsNull());
	auto* Default = NewObject<UFOLDExperienceDefinition>();
	auto* Override = NewObject<UFOLDExperienceDefinition>();
	Data->DefaultExperience = Default;
	Data->MapExperiences.Add(Map, TSoftObjectPtr<UFOLDExperienceDefinition>(Override));
	TestTrue(TEXT("Map beats project default"),
		Assets->SelectExperience(*Data, Map, TEXT("?Other=42"), Selected, Error) && Selected.Get() == Override);
	auto* Level = NewObject<UFOLDExperienceDefinition>();
	const TSoftObjectPtr<UFOLDExperienceDefinition> LevelOverride(Level);
	TestTrue(TEXT("World Settings take precedence over a map binding"),
		Assets->SelectExperience(*Data, Map, FString(), Selected, Error, LevelOverride) && Selected.Get() == Level);
	TestTrue(TEXT("Other package uses project default"),
		Assets->SelectExperience(*Data, FName(TEXT("/Game/Other/Override")), FString(), Selected, Error) && Selected.Get() == Default);
	TestFalse(TEXT("Invalid URL override never falls back"), Assets->SelectExperience(*Data, Map,
		TEXT("?Experience=Missing_FOLD_Automation_Experience"), Selected, Error, LevelOverride));
	TestTrue(TEXT("Report unknown scenario without stale selection"), !Error.IsEmpty() && Selected.IsNull());
	Data->MapExperiences.FindChecked(Map).Reset();
	TestFalse(TEXT("Empty map override rejected"), Assets->SelectExperience(*Data, Map, FString(), Selected, Error));
	Override->CharacterAbilitySets.Add(nullptr);
	TestFalse(TEXT("Null grant rejected"), Override->ValidateConfiguration(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDGameDataValidationTest, "FOLD.Experience.GameData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDGameDataValidationTest::RunTest(const FString& Parameters)
{
	auto* Data = NewObject<UFOLDGameData>();
	FString Error;
	TestFalse(TEXT("Missing defaults"), Data->ValidateConfiguration(Error));
	Data->DefaultExperience = NewObject<UFOLDExperienceDefinition>(Data);
	TestFalse(TEXT("Missing new game map"), Data->ValidateConfiguration(Error));
	Data->NewGameMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/Start.Start")));
	TestTrue(TEXT("Valid defaults"), Data->ValidateConfiguration(Error));
	Data->MapExperiences.Add(FName(TEXT("ShortName")), Data->DefaultExperience);
	TestFalse(TEXT("Map key must be a long package name"), Data->ValidateConfiguration(Error));
	Data->MapExperiences.Reset();
	Data->MapExperiences.Add(FName(TEXT("/Game/Maps/Start")));
	TestFalse(TEXT("Empty map binding"), Data->ValidateConfiguration(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDExperienceValidationTest, "FOLD.Experience.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDExperienceValidationTest::RunTest(const FString& Parameters)
{
	auto* Scenario = NewObject<UFOLDExperienceDefinition>();
	auto* Set = NewObject<UFOLDAbilitySet>();
	Scenario->CharacterAbilitySets.Add(Set);
	FString Error;
	Scenario->GameFeaturesToEnable = { TEXT("FrontEnd"), TEXT("frontend") };
	TestFalse(TEXT("Duplicate Game Feature"), Scenario->ValidateConfiguration(Error));
	Scenario->GameFeaturesToEnable = { TEXT("file:NotAPluginName") };
	TestFalse(TEXT("Plugin URLs are not scenario names"), Scenario->ValidateConfiguration(Error));
	Scenario->GameFeaturesToEnable.Reset();
	Scenario->RequiredAssets.AddDefaulted();
	TestFalse(TEXT("Empty dependency"), Scenario->ValidateConfiguration(Error));
	Scenario->RequiredAssets.Reset();
	Set->Abilities.Add(nullptr);
	TestFalse(TEXT("Nested empty ability"), Scenario->ValidateConfiguration(Error));
	Set->Abilities[0] = UFOLDGameplayAbility::StaticClass();
	TestFalse(TEXT("Abstract grant"), Scenario->ValidateConfiguration(Error));
	Set->Abilities[0] = UFOLDGameplayAbilityMove::StaticClass();
	TestTrue(TEXT("Concrete grant"), Scenario->ValidateConfiguration(Error) && Error.IsEmpty());

	Scenario->bEnablePlayerControls = true;
	TestFalse(TEXT("Playable map requires controller configuration"), Scenario->ValidateConfiguration(Error));
	auto* Controls = NewObject<UPlayerControllerConfig>();
	Scenario->ControllerConfig = Controls;
	Controls->CursorContextClass = UFOLDCursorComponent::StaticClass();
	Controls->InputHandlerClass = UFOLDPlayerInputHandler::StaticClass();
	Controls->InputConfig = NewObject<UInputConfig>();
	TestFalse(TEXT("Missing mapping"), Scenario->ValidateConfiguration(Error));
	Controls->InputConfig->InputMappingContext = NewObject<UInputMappingContext>();
	TestTrue(TEXT("Usable input"), Scenario->ValidateConfiguration(Error));
	Controls->InputHandlerClass = UFOLDInputComponent::StaticClass();
	TestFalse(TEXT("Abstract handler"), Scenario->ValidateConfiguration(Error));
	Scenario->bEnablePlayerControls = false;
	TestTrue(TEXT("Front-end ignores controls"), Scenario->ValidateConfiguration(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDExperienceStartupTest, "FOLD.Experience.Startup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDExperienceStartupTest::RunTest(const FString& Parameters)
{
	const auto* Assets = Cast<UFOLDAssetManager>(UAssetManager::GetIfInitialized());
	if (!TestNotNull(TEXT("Asset manager"), Assets)) return false;
	using FManager = UFOLDExperienceManagerComponent;
	auto* Manager = NewObject<FManager>();
	const FName Map(TEXT("/Game/Maps/L_FOLDSettlement"));
	int32 WorldStarts = 0;
	int32 Notices = 0;
	const auto Listener = FManager::FReadyEvent::FDelegate::CreateLambda([&](const UFOLDExperienceDefinition& Active)
	{
		++Notices;
		TestTrue(TEXT("Ready before notification"), Manager->IsReady() && Manager->GetExperience() == &Active);
		TestFalse(TEXT("No recursive completion"), Manager->CompleteStartup());
	});
	Manager->CallOrRegisterOnReady(Listener);
	const auto Removed = Manager->CallOrRegisterOnReady(Listener);
	Manager->UnregisterOnReady(Removed);
	const auto Prepare = [&](const UFOLDExperienceDefinition& Active, FString&)
	{
		++WorldStarts;
		TestTrue(TEXT("Scenario available during restoration"), Manager->GetExperience() == &Active);
		TestFalse(TEXT("No completion during restoration"), Manager->CompleteStartup());
		return true;
	};
	TestFalse(TEXT("Cannot skip preparation"), Manager->CompleteStartup());
	TestFalse(TEXT("No restore before loading"), Manager->PrepareWorld(Prepare));
	int32 Loaded = 0;
	auto Completion = FSimpleDelegate::CreateLambda([&Loaded]() { ++Loaded; });
	Manager->StartLoading({}, Map, FString(), Completion);
	Manager->StartLoading({}, Map, FString(), Completion);
	TestEqual(TEXT("One load completion"), Loaded, 1);
	FString Reason;
	TestTrue(TEXT("Keep the screen through restoration"), Manager->ShouldShowLoadingScreen(Reason) && !Reason.IsEmpty());
	TestTrue(TEXT("Prepare map once"), Manager->PrepareWorld(Prepare));
	TestFalse(TEXT("No double restoration"), Manager->PrepareWorld(Prepare));
	TestTrue(TEXT("Prepared before BeginPlay"), Manager->GetState() == EFOLDExperienceState::Prepared && Notices == 0);
	TestTrue(TEXT("Complete startup"), Manager->CompleteStartup());
	TestFalse(TEXT("Release screen on Ready"), Manager->ShouldShowLoadingScreen(Reason));
	TestEqual(TEXT("One live listener"), Notices, 1);
	Manager->CallOrRegisterOnReady(Listener);
	TestEqual(TEXT("Late listener called immediately"), Notices, 2);
	TestFalse(TEXT("Cannot complete twice"), Manager->CompleteStartup());
	TestEqual(TEXT("Restore only once"), WorldStarts, 1);

	auto* Failed = NewObject<FManager>();
	Failed->CallOrRegisterOnReady(Listener);
	Failed->StartLoading({}, Map, FString(), {});
	TestFalse(TEXT("Configuration failure"), Failed->PrepareWorld(
		[](const UFOLDExperienceDefinition&, FString& Error)
		{
			Error = TEXT("Test failure");
			return false;
		}));
	TestTrue(TEXT("Failure is terminal"), Failed->GetState() == EFOLDExperienceState::Failed &&
		Failed->GetFailureReason() == TEXT("Test failure") && !Failed->CompleteStartup());
	TestNull(TEXT("No stale definition"), Failed->GetExperience());
	TestEqual(TEXT("No notice on failure"), Notices, 2);
	TestFalse(TEXT("No unfinished work on failure"), Failed->ShouldShowLoadingScreen(Reason));
	Manager->Stop();
	TestTrue(TEXT("Stopped"), Manager->GetState() == EFOLDExperienceState::Stopped && !Manager->GetExperience());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDCampaignLifetimeTest, "FOLD.Campaign.Lifetime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDCampaignLifetimeTest::RunTest(const FString& Parameters)
{
	auto* Campaign = NewObject<UFOLDCampaignSubsystem>(NewObject<UGameInstance>());
	TestNull(TEXT("No party before campaign startup"), Campaign->GetPlayerParty());
	Campaign->EnsureStarted();
	const FGuid ID = Campaign->GetCampaignID();
	const FGuid Leader = FGuid::NewGuid();
	auto* Party = Campaign->GetPlayerParty();
	if (!TestNotNull(TEXT("Campaign party"), Party)) return false;
	Party->BindPlayer(Leader);
	Campaign->EnsureStarted();
	TestTrue(TEXT("Travel keeps the campaign"), ID.IsValid() && ID == Campaign->GetCampaignID());
	TestTrue(TEXT("Travel keeps party members"), Campaign->GetPlayerParty() == Party && Party->ContainsMember(Leader));
	auto* Other = NewObject<UFOLDCampaignSubsystem>(NewObject<UGameInstance>());
	Other->EnsureStarted();
	TestTrue(TEXT("Separate game instances"), Other->GetCampaignID() != ID && Other->GetPlayerParty() != Party);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDTravelSnapshotTest, "FOLD.Travel.Snapshot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDTravelSnapshotTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World)) return false;
	auto* Actor = World->SpawnActor<AStaticMeshActor>();
	if (!TestNotNull(TEXT("Test actor"), Actor))
	{
		World->DestroyWorld(false);
		return false;
	}
	auto* Identity = NewObject<UFOLDIdentityComponent>(Actor);
	Actor->AddInstanceComponent(Identity);
	Identity->RegisterComponent();
	const FGuid ID = Identity->GetID();
	TestTrue(TEXT("Registered identity"), ID.IsValid());

	auto* Storage = NewObject<UFOLDActorsDataStorage>(NewObject<UGameInstance>());
	TMap<FGuid, TWeakObjectPtr<AActor>> Actors;
	Actors.Add(ID, Actor);
	TestTrue(TEXT("Save valid snapshot"), Storage->StoreActors(Actors));
	const FVector Previous = Storage->GetActorData(ID).Transform.GetLocation();
	Actor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
	TestTrue(TEXT("Move between captures"), Actor->SetActorLocation(Previous + FVector(100., 0., 0.)));
	const FGuid Missing = FGuid::NewGuid();
	Actors.Add(Missing, TWeakObjectPtr<AActor>());
	TestFalse(TEXT("Reject incomplete snapshot"), Storage->StoreActors(Actors));
	TestTrue(TEXT("Previous location preserved"), Storage->GetActorData(ID).Transform.GetLocation() == Previous);
	TestFalse(TEXT("Missing actor not written"), Storage->ContainsActorData(Missing));
	Actors.Remove(Missing);
	TestTrue(TEXT("Can retry"), Storage->StoreActors(Actors));
	TestTrue(TEXT("New snapshot committed"), Storage->GetActorData(ID).Transform.GetLocation() != Previous);
	World->DestroyWorld(false);
	return true;
}
#endif
