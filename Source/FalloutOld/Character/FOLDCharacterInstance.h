#pragma once

#include "CoreMinimal.h"
#include "Entities/FOLDEntity.h"
#include "FOLDCharacterInstance.generated.h"

class UFOLDItemInstance;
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

	UPROPERTY(BlueprintReadOnly, Category="Character")
	TArray<TObjectPtr<UFOLDItemInstance>> Inventory;

	UFUNCTION(BlueprintCallable, Category="Character")
	bool AddItem(UFOLDItemInstance* Item);

	void Capture(const UAbilitySystemComponent& ASC);
	void Apply(UAbilitySystemComponent& ASC) const;
};
