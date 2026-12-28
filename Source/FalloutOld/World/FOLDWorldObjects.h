#pragma once

#include "GameplayActors/Doors/DoorBase.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbility.h"
#include "FOLDWorldObjects.generated.h"

class AFOLDCharacter;
class UFOLDItemDefinition;
class UStaticMeshComponent;

UCLASS()
class FALLOUTOLD_API AFOLDGate : public ADoorBase
{
	GENERATED_BODY()

public:
	AFOLDGate();
	virtual bool CanOpen(const AActor* User) const override;
	virtual void SetDoorState(bool bOpened) override;
	virtual void Open() override;
	virtual void Close() override;
	virtual void Interact_Implementation(const AActor* InInstigator) override;

	UPROPERTY(EditAnywhere, Category="Lock")
	TObjectPtr<UFOLDItemDefinition> Key;

	UPROPERTY(EditAnywhere, Category="Lock")
	FGameplayTag BypassSkill;

	UPROPERTY(EditAnywhere, Category="Lock")
	int32 Difficulty = 50;

	UPROPERTY(VisibleAnywhere, Category="Gate")
	TObjectPtr<UStaticMeshComponent> Panel;

	UPROPERTY(EditAnywhere, Category="Gate")
	FVector OpenOffset = FVector(100, 100, 0);
};

USTRUCT(BlueprintType)
struct FFOLDStoredGoods
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category="Storage")
	TObjectPtr<UFOLDItemDefinition> Item;

	UPROPERTY(EditAnywhere, SaveGame, Category="Storage", meta=(ClampMin="1"))
	int32 Amount = 1;
};

UCLASS()
class FALLOUTOLD_API AFOLDStation : public AFOLDActor, public IFOLDInteractionTarget
{
	GENERATED_BODY()

public:
	AFOLDStation();
	virtual TArray<FFOLDInteractionOption> GatherInteractionOptions_Implementation(
		const FFOLDInteractionQuery& Query) const override;
	bool Take(AFOLDCharacter& Actor, int32 Index);

	UPROPERTY(EditAnywhere, SaveGame, Category="Storage")
	TArray<FFOLDStoredGoods> Goods;

	UPROPERTY(EditAnywhere, Category="Storage")
	FGameplayTag OwnerFaction;

	UPROPERTY(EditAnywhere, Category="Travel")
	TSoftObjectPtr<UWorld> Destination;

	UPROPERTY(EditAnywhere, Category="Travel")
	FGameplayTag Arrival;

	UPROPERTY(EditAnywhere, Category="Travel")
	int32 Minutes = 0;

	UPROPERTY(VisibleAnywhere, Category="Station")
	TObjectPtr<UStaticMeshComponent> Model;
};

UCLASS()
class FALLOUTOLD_API UFOLDWorldInteraction : public UFOLDGameplayAbility
{
	GENERATED_BODY()

public:
	static void Offer(TArray<FFOLDInteractionOption>& Options, FGameplayTag Tag, const FText& Text);
	static void Gather(const FFOLDInteractionQuery& Query, TArray<FFOLDInteractionOption>& Options);

protected:
	virtual bool PrepareExecution(const FGameplayEventData* Event) override;
	virtual void ExecuteAbility() override;

private:
	bool Execute(AFOLDCharacter& Actor, AActor& Target);
	FGameplayTag Operation;
	TWeakObjectPtr<AActor> Subject;
};
