#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/StreamableManager.h"
#include "LoadingProcessInterface.h"
#include "FOLDExperienceManagerComponent.generated.h"

class UFOLDGameData;
class UFOLDExperienceDefinition;
class UFOLDExperienceManagerComponent;

UENUM(BlueprintType)
enum class EFOLDExperienceState : uint8
{
	Unloaded,
	LoadingGameData,
	LoadingExperience,
	ActivatingFeatures,
	LoadingAssets,
	Loaded,
	Restoring,
	Prepared,
	Ready,
	Failed,
	Stopped
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDExperienceReadyMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Experience")
	TObjectPtr<UFOLDExperienceManagerComponent> Manager;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFOLDExperienceReady, const UFOLDExperienceDefinition*, Experience);

// World-local load ownership. GameMode is the only caller that can start gameplay.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDExperienceManagerComponent : public UActorComponent, public ILoadingProcessInterface
{
	GENERATED_BODY()

public:
	static UFOLDExperienceManagerComponent* Find(const UWorld* World);

	UFUNCTION(BlueprintPure, Category="Experience")
	EFOLDExperienceState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category="Experience")
	bool IsReady() const { return State == EFOLDExperienceState::Ready; }

	UFUNCTION(BlueprintPure, Category="Experience")
	const UFOLDExperienceDefinition* GetExperience() const { return Experience; }

	UFUNCTION(BlueprintPure, Category="Experience")
	const UFOLDGameData* GetGameData() const { return GameData; }

	UFUNCTION(BlueprintPure, Category="Experience")
	FString GetFailureReason() const { return FailureReason; }

	UPROPERTY(BlueprintAssignable, Category="Experience")
	FFOLDExperienceReady OnReady;

	DECLARE_MULTICAST_DELEGATE_OneParam(FReadyEvent, const UFOLDExperienceDefinition&);
	FDelegateHandle CallOrRegisterOnReady(FReadyEvent::FDelegate Callback);
	void UnregisterOnReady(FDelegateHandle Handle) { ReadyEvent.Remove(Handle); }

	virtual bool ShouldShowLoadingScreen(FString& OutReason) const override;

	// Completion may run inline for native defaults and resident assets.
	void StartLoading(const TSoftObjectPtr<UFOLDGameData>& ProjectData, FName MapPackage,
		FString Options, FSimpleDelegate Completion, FSimpleDelegate OnAborted = FSimpleDelegate());
	bool PrepareWorld(TFunctionRef<bool(const UFOLDExperienceDefinition&, FString&)> ConfigureWorld);
	bool CompleteStartup();

protected:
	virtual void OnUnregister() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	friend class FFOLDExperienceStartupTest;
	friend class FFOLDExperienceCancellationTest;
	void RequestAssets(TArray<FSoftObjectPath> Paths, FStreamableDelegate Completion);
	void OnGameDataLoaded();
	void OnExperienceLoaded();
	void ActivateNextFeature();
	void OnFeatureActivated(bool bSuccess);
	void OnAssetsLoaded();
	void OnLoadCancelled();
	void OnWorldTearDown(UWorld* InWorld);
	void Fail(FString Reason);
	void Stop();
	void ReleaseResources();

	FName Package;
	FString TravelOptions;
	TSoftObjectPtr<UFOLDGameData> RequestedData;
	TSoftObjectPtr<UFOLDExperienceDefinition> Selection;
	TSharedPtr<FStreamableHandle> Stream;
	TArray<FString> FeatureURLs;
	TArray<FSoftObjectPath> Dependencies;
	FSimpleDelegate LoadFinished;
	FSimpleDelegate LoadAborted;
	FDelegateHandle TearDownHandle;

	UPROPERTY(Transient)
	TObjectPtr<const UFOLDGameData> GameData;

	UPROPERTY(Transient)
	TObjectPtr<const UFOLDExperienceDefinition> Experience;

	EFOLDExperienceState State = EFOLDExperienceState::Unloaded;
	FReadyEvent ReadyEvent;
	FString FailureReason;
};
