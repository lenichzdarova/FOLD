#include "Core/Experience/FOLDExperienceManagerComponent.h"

#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDGameFeatureSubsystem.h"
#include "Core/FOLDAssetManager.h"
#include "Core/FOLDGameData.h"
#include "Core/FOLDGameState.h"
#include "Core/FOLDWorldSettings.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFeaturesSubsystem.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameFramework/GameplayMessageSubsystem.h"

UFOLDExperienceManagerComponent* UFOLDExperienceManagerComponent::Find(const UWorld* World)
{
	const auto* StateActor = World ? World->GetGameState<AFOLDGameState>() : nullptr;
	return StateActor ? StateActor->ExperienceManager.Get() : nullptr;
}

FDelegateHandle UFOLDExperienceManagerComponent::CallOrRegisterOnReady(FReadyEvent::FDelegate Callback)
{
	if (IsReady())
	{
		Callback.ExecuteIfBound(*Experience);
		return {};
	}
	if (State == EFOLDExperienceState::Failed || State == EFOLDExperienceState::Stopped) return {};
	return ReadyEvent.Add(MoveTemp(Callback));
}

bool UFOLDExperienceManagerComponent::ShouldShowLoadingScreen(FString& OutReason) const
{
	if (IsReady() || State == EFOLDExperienceState::Failed || State == EFOLDExperienceState::Stopped) return false;
	OutReason = FString::Printf(TEXT("FOLD experience: %s"), *UEnum::GetValueAsString(State));
	return true;
}

void UFOLDExperienceManagerComponent::StartLoading(const TSoftObjectPtr<UFOLDGameData>& ProjectData, FName MapPackage,
	FString Options, FSimpleDelegate Completion, FSimpleDelegate OnAborted)
{
	if (State != EFOLDExperienceState::Unloaded) return;
	State = EFOLDExperienceState::LoadingGameData;
	Package = MapPackage;
	TravelOptions = MoveTemp(Options);
	LoadFinished = MoveTemp(Completion);
	LoadAborted = MoveTemp(OnAborted);

	// EndPlay is not guaranteed for a world torn down before BeginPlay.
	if (GetWorld())
	{
		TearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &ThisClass::OnWorldTearDown);
	}
	RequestedData = ProjectData;
	if (RequestedData.IsNull() || RequestedData.IsValid()) return OnGameDataLoaded();
	RequestAssets({ RequestedData.ToSoftObjectPath() }, FStreamableDelegate::CreateUObject(this, &ThisClass::OnGameDataLoaded));
}

void UFOLDExperienceManagerComponent::RequestAssets(TArray<FSoftObjectPath> Paths, FStreamableDelegate Completion)
{
	// Bind after taking ownership. A completed request may advance to the next load immediately.
	Stream = UAssetManager::Get().LoadAssetList(MoveTemp(Paths), FStreamableDelegate(),
		FStreamableManager::AsyncLoadHighPriority, TEXT("FOLD experience"));
	if (!Stream || Stream->WasCanceled()) return Fail(TEXT("Cannot start experience asset load"));
	if (Stream->HasLoadCompleted())
	{
		Completion.ExecuteIfBound();
		return;
	}
	if (!Stream->BindCancelDelegate(FStreamableDelegate::CreateUObject(this, &ThisClass::OnLoadCancelled))
		|| !Stream->BindCompleteDelegate(MoveTemp(Completion)))
	{
		Fail(TEXT("Cannot observe experience asset load"));
	}
}

void UFOLDExperienceManagerComponent::OnGameDataLoaded()
{
	if (State != EFOLDExperienceState::LoadingGameData) return;
	const auto* Assets = Cast<UFOLDAssetManager>(UAssetManager::GetIfInitialized());
	if (!Assets) return Fail(TEXT("FOLD asset manager unavailable"));
	GameData = RequestedData.IsNull() ? GetDefault<UFOLDGameData>() : RequestedData.Get();
	if (!GameData) return Fail(FString::Printf(TEXT("Cannot load GameData %s"), *RequestedData.ToString()));
	Stream.Reset();

	FString Error;
	if (!RequestedData.IsNull() && !GameData->ValidateConfiguration(Error)) return Fail(MoveTemp(Error));
	const auto* Settings = GetWorld() ? Cast<AFOLDWorldSettings>(GetWorld()->GetWorldSettings()) : nullptr;
	const auto WorldOverride = Settings ? Settings->DefaultExperience : TSoftObjectPtr<UFOLDExperienceDefinition>();
	if (!Assets->SelectExperience(*GameData, Package, TravelOptions, Selection, Error, WorldOverride))
		return Fail(MoveTemp(Error));
	State = EFOLDExperienceState::LoadingExperience;
	if (Selection.IsNull() || Selection.IsValid()) return OnExperienceLoaded();
	RequestAssets({ Selection.ToSoftObjectPath() }, FStreamableDelegate::CreateUObject(this, &ThisClass::OnExperienceLoaded));
}

void UFOLDExperienceManagerComponent::OnExperienceLoaded()
{
	if (State != EFOLDExperienceState::LoadingExperience) return;
	Experience = Selection.IsNull() ? GetDefault<UFOLDExperienceDefinition>() : Selection.Get();
	if (!Experience) return Fail(FString::Printf(TEXT("Cannot load experience %s"), *Selection.ToString()));
	Stream.Reset();

	FString Error;
	if (!Experience->ValidateConfiguration(Error)) return Fail(MoveTemp(Error));
	State = EFOLDExperienceState::ActivatingFeatures;
	ActivateNextFeature();
}

void UFOLDExperienceManagerComponent::ActivateNextFeature()
{
	const auto& Names = Experience->GameFeaturesToEnable;
	if (FeatureURLs.Num() < Names.Num())
	{
		const FString& Name = Names[FeatureURLs.Num()];
		FString URL;
		auto* Features = GEngine ? GEngine->GetEngineSubsystem<UFOLDGameFeatureSubsystem>() : nullptr;
		if (!Features || !UGameFeaturesSubsystem::Get().GetPluginURLByName(Name, URL) || FeatureURLs.Contains(URL))
		{
			return Fail(FString::Printf(TEXT("Unknown or duplicate Game Feature '%s'"), *Name));
		}
		FeatureURLs.Add(URL);
		Features->Acquire(URL, UFOLDGameFeatureSubsystem::FOnActivated::CreateUObject(this, &ThisClass::OnFeatureActivated));
		return;
	}

	State = EFOLDExperienceState::LoadingAssets;
	TSet<FSoftObjectPath> Paths;
	for (const auto& Asset : Experience->RequiredAssets) Paths.Add(Asset.ToSoftObjectPath());
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AFOLDCharacter> It(World); It; ++It)
		{
			if (!It->Template.IsNull()) Paths.Add(It->Template.ToSoftObjectPath());
		}
	}
	Dependencies = Paths.Array();
	if (Dependencies.IsEmpty()) return OnAssetsLoaded();
	RequestAssets(Dependencies, FStreamableDelegate::CreateUObject(this, &ThisClass::OnAssetsLoaded));
}

void UFOLDExperienceManagerComponent::OnFeatureActivated(bool bSuccess)
{
	if (State != EFOLDExperienceState::ActivatingFeatures) return;
	if (!bSuccess) return Fail(FString::Printf(TEXT("Cannot activate Game Feature %s"), *FeatureURLs.Last()));
	ActivateNextFeature();
}

void UFOLDExperienceManagerComponent::OnAssetsLoaded()
{
	if (State != EFOLDExperienceState::LoadingAssets) return;
	for (const FSoftObjectPath& Path : Dependencies)
	{
		if (!IsValid(Path.ResolveObject())) return Fail(FString::Printf(TEXT("Missing experience asset %s"), *Path.ToString()));
	}
	// Keep the handle alive until shutdown, including across world restoration.
	State = EFOLDExperienceState::Loaded;
	LoadAborted.Unbind();
	auto Completion = MoveTemp(LoadFinished);
	Completion.ExecuteIfBound();
}

bool UFOLDExperienceManagerComponent::PrepareWorld(
	TFunctionRef<bool(const UFOLDExperienceDefinition&, FString&)> ConfigureWorld)
{
	if (State != EFOLDExperienceState::Loaded) return false;
	State = EFOLDExperienceState::Restoring;
	FString Error;
	if (!ConfigureWorld(*Experience, Error))
	{
		if (State == EFOLDExperienceState::Restoring) Fail(MoveTemp(Error));
		return false;
	}
	if (State != EFOLDExperienceState::Restoring) return false;
	State = EFOLDExperienceState::Prepared;
	return true;
}

void UFOLDExperienceManagerComponent::OnLoadCancelled()
{
	if (State == EFOLDExperienceState::LoadingGameData || State == EFOLDExperienceState::LoadingExperience
		|| State == EFOLDExperienceState::LoadingAssets) Fail(TEXT("Experience streaming cancelled"));
}

void UFOLDExperienceManagerComponent::Fail(FString Reason)
{
	State = EFOLDExperienceState::Failed;
	LoadAborted.Unbind();
	FailureReason = Reason.IsEmpty() ? TEXT("World preparation failed") : MoveTemp(Reason);
	auto Completion = MoveTemp(LoadFinished);
	ReleaseResources();
	if (State == EFOLDExperienceState::Failed) Completion.ExecuteIfBound();
}

bool UFOLDExperienceManagerComponent::CompleteStartup()
{
	if (State != EFOLDExperienceState::Prepared) return false;
	State = EFOLDExperienceState::Ready;
	ReadyEvent.Broadcast(*Experience);
	ReadyEvent.Clear();
	if (!IsReady()) return false;
	OnReady.Broadcast(Experience.Get());
	OnReady.Clear();

	if (IsReady() && GetWorld() && UGameplayMessageSubsystem::HasInstance(this))
	{
		FFOLDExperienceReadyMessage Message;
		Message.Manager = this;
		UGameplayMessageSubsystem::Get(this).BroadcastMessage(FOLDTags::ExperienceReady, Message);
	}
	return IsReady();
}

void UFOLDExperienceManagerComponent::OnWorldTearDown(UWorld* InWorld)
{
	if (InWorld == GetWorld()) Stop();
}

void UFOLDExperienceManagerComponent::OnUnregister()
{
	Stop();
	Super::OnUnregister();
}

void UFOLDExperienceManagerComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Stop();
	Super::EndPlay(Reason);
}

void UFOLDExperienceManagerComponent::Stop()
{
	if (State == EFOLDExperienceState::Unloaded || State == EFOLDExperienceState::Stopped) return;
	State = EFOLDExperienceState::Stopped;
	LoadFinished.Unbind();
	// Only a destination still waiting for its data owns an unfinished travel or slot request.
	auto Aborted = MoveTemp(LoadAborted);
	Aborted.ExecuteIfBound();
	ReleaseResources();
}

void UFOLDExperienceManagerComponent::ReleaseResources()
{
	FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHandle);
	TearDownHandle.Reset();
	ReadyEvent.Clear();
	OnReady.Clear();
	Experience = nullptr;
	GameData = nullptr;
	RequestedData.Reset();
	Selection.Reset();
	Dependencies.Reset();
	auto Handle = MoveTemp(Stream);
	if (Handle && !Handle->HasLoadCompleted()) Handle->CancelHandle();
	Handle.Reset();

	auto Releasing = MoveTemp(FeatureURLs);
	if (Releasing.IsEmpty()) return;
	if (auto* Features = GEngine ? GEngine->GetEngineSubsystem<UFOLDGameFeatureSubsystem>() : nullptr)
	{
		for (int32 Index = Releasing.Num() - 1; Index >= 0; --Index) Features->Release(Releasing[Index]);
	}
}
