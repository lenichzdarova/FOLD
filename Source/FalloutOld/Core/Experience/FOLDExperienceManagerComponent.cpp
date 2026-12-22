#include "Core/Experience/FOLDExperienceManagerComponent.h"

#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/FOLDAssetManager.h"
#include "Core/FOLDGameData.h"
#include "Core/FOLDGameState.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/World.h"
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

bool UFOLDExperienceManagerComponent::Prepare(const UFOLDAssetManager& Assets, FName MapPackage,
	const FString& Options, TFunctionRef<bool(const UFOLDExperienceDefinition&, FString&)> ConfigureWorld)
{
	if (State != EFOLDExperienceState::Unloaded) return false;
	State = EFOLDExperienceState::Loading;

	FString Error;
	GameData = Assets.LoadGameData(Error);
	if (!GameData) return Fail(MoveTemp(Error));
	Experience = Assets.LoadExperience(*GameData, MapPackage, Options, Error);
	if (!Experience || !Experience->ValidateConfiguration(Error)) return Fail(MoveTemp(Error));

	// World restoration may invoke Blueprint callbacks. Never prepare or announce a world twice.
	if (!ConfigureWorld(*Experience, Error)) return Fail(MoveTemp(Error));
	if (State != EFOLDExperienceState::Loading) return false;
	State = EFOLDExperienceState::Prepared;
	return true;
}

bool UFOLDExperienceManagerComponent::Fail(FString Reason)
{
	if (State != EFOLDExperienceState::Loading) return false;
	State = EFOLDExperienceState::Failed;
	FailureReason = Reason.IsEmpty() ? TEXT("World preparation failed") : MoveTemp(Reason);
	Experience = nullptr;
	GameData = nullptr;
	ReadyEvent.Clear();
	OnReady.Clear();
	return false;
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

void UFOLDExperienceManagerComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	State = EFOLDExperienceState::Stopped;
	ReadyEvent.Clear();
	OnReady.Clear();
	Experience = nullptr;
	GameData = nullptr;
	Super::EndPlay(Reason);
}
