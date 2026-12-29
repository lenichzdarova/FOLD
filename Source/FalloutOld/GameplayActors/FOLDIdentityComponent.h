#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "FOLDIdentityComponent.generated.h"

UCLASS(BlueprintType, ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class FALLOUTOLD_API UFOLDIdentityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFOLDIdentityComponent();

	const FGuid& GetID() const { return Guid; }
	const FGameplayTag& GetTag() const { return Tag; }

protected:
	virtual void OnRegister() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool RegisterRole();
	friend class FFOLDWorldRestore;
	friend class FFOLDWorldRestoreTest;
	friend class UFOLDEntitySpawnSubsystem;
	friend class AFOLDItemActor;
	friend class AFOLDCharacter;
	friend class AFOLDPartyArrival;
	void SetID(const FGuid& NewID) { Guid = NewID; }

	// The GUID is the key of the world snapshot. Component bytes must never overwrite it.
	UPROPERTY(VisibleAnywhere, NonPIEDuplicateTransient, Category="Identity")
	FGuid Guid;

	UPROPERTY(EditAnywhere, SaveGame, Category="Identity", meta=(Categories="Actors"))
	FGameplayTag Tag;
};
