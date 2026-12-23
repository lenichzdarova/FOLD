#pragma once

#include "CoreMinimal.h"
#include "Entities/FOLDEntity.h"
#include "FOLDCharacterInstance.generated.h"

class UFOLDItemInstance;
class UFOLDItemDefinition;
class UAbilitySystemComponent;

// Base values only. Active modifiers belong to GAS, not this snapshot.
USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDCharacterState
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Character")
	float Health = 30.f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Character")
	float MaxHealth = 30.f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Character")
	float ActionPoints = 8.f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Character")
	float MaxActionPoints = 8.f;
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDCharacterInstance : public UFOLDEntityInstance
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Character")
	FFOLDCharacterState Snapshot;

	UFUNCTION(BlueprintCallable, Category="Character")
	bool AddItem(UFOLDItemInstance* Item);

	int64 CountItems(const UFOLDItemDefinition* ItemType) const;
	bool ConsumeItems(UFOLDItemDefinition* ItemType, int64 Amount);

	void Capture(const UAbilitySystemComponent& ASC);
	void Apply(UAbilitySystemComponent& ASC) const;

private:
	friend class UFOLDEntitySpawnSubsystem;
	bool CanAccept(const UFOLDItemInstance* Item) const;
	void AttachItem(UFOLDItemInstance& Item, int32 Index = INDEX_NONE);
	int32 DetachItem(UFOLDItemInstance& Item);

	UPROPERTY(BlueprintReadOnly, Category="Character", meta=(AllowPrivateAccess="true"))
	TArray<TObjectPtr<UFOLDItemInstance>> Inventory;
};
