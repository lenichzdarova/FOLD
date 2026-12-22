#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FOLDExperienceManagerComponent.generated.h"

class UFOLDAssetManager;
class UFOLDGameData;
class UFOLDExperienceDefinition;
class UFOLDExperienceManagerComponent;

UENUM(BlueprintType)
enum class EFOLDExperienceState : uint8
{
	Unloaded,
	Loading,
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

// Owned by GameState. Only the game mode drives the two startup phases.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDExperienceManagerComponent : public UActorComponent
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

	bool Prepare(const UFOLDAssetManager& Assets, FName MapPackage, const FString& Options,
		TFunctionRef<bool(const UFOLDExperienceDefinition&, FString&)> ConfigureWorld);
	bool CompleteStartup();

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool Fail(FString Reason);

	UPROPERTY(Transient)
	TObjectPtr<const UFOLDGameData> GameData;

	UPROPERTY(Transient)
	TObjectPtr<const UFOLDExperienceDefinition> Experience;

	EFOLDExperienceState State = EFOLDExperienceState::Unloaded;
	FReadyEvent ReadyEvent;
	FString FailureReason;
};
