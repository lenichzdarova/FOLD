#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Rules/FOLDAttributes.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PersistentDataSubsystem.generated.h"

class UFOLDEntityInstance;
class UFOLDCharacterDefinition;
class UFOLDSaveGame;
class IFOLDSaveParticipant;

UENUM(BlueprintType)
enum class EFOLDSlotResult : uint8
{
	Saved, TravelRequested, InvalidName, Busy, NotReady, WriteFailed, ReadFailed,
	Corrupt, UnsupportedVersion, MissingContent, BackupTravelRequested
};

UCLASS()
class FALLOUTOLD_API UPersistentDataSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Save")
	EFOLDSlotResult SaveGame(const FString& Name);

	UFUNCTION(BlueprintCallable, Category="Save")
	EFOLDSlotResult LoadGame(const FString& Name);

	bool StartCampaign(const FFOLDAttributes& Attributes, const FGameplayTagContainer& Skills);
	TOptional<EFOLDSlotResult> SaveBlocker(const FString& Name) const;
	TOptional<EFOLDSlotResult> LoadBlocker(const FString& Name) const;

	bool HasPendingLoad() const { return Pending != nullptr; }
	bool IsBusy() const { return bBusy || HasPendingLoad(); }
	virtual void Deinitialize() override;

private:
	friend class AFOLDGameMode;
	bool CommitLoad(UWorld& World, const FString& Options, FString& OutError);
	TArray<IFOLDSaveParticipant*> Participants() const;
	bool Capture(UFOLDSaveGame& Save);
	bool StageEntities(const UFOLDSaveGame& Save);
	void ClearPending();
	void TravelFailed(UWorld* World, ETravelFailure::Type Failure, const FString& Reason);

	UPROPERTY(Transient)
	TObjectPtr<UFOLDSaveGame> Pending;

	UPROPERTY(Transient)
	TMap<FGuid, TObjectPtr<UFOLDEntityInstance>> Staged;

	bool RequestTravel(UFOLDSaveGame& Save);

	UPROPERTY(Transient)
	TObjectPtr<UFOLDCharacterDefinition> NewHero;
	FFOLDAttributes Allocation;
	FGameplayTagContainer TaggedSkills;
	FGuid Ticket;
	bool bBusy = false;
};
