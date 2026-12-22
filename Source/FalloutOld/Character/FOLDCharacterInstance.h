#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FOLDCharacterInstance.generated.h"

class UCharacterTemplate;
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
class FALLOUTOLD_API UFOLDCharacterInstance : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category="Character")
	FGuid InstanceID;

	UPROPERTY(BlueprintReadOnly, Category="Character")
	TObjectPtr<UCharacterTemplate> Definition;

	UPROPERTY(BlueprintReadOnly, Category="Character")
	FFOLDCharacterState Snapshot;

	void Capture(const UAbilitySystemComponent& ASC);
	void Apply(UAbilitySystemComponent& ASC) const;
};

UCLASS()
class FALLOUTOLD_API UFOLDCharacterRegistry : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFOLDCharacterInstance* Resolve(FGuid ID, UCharacterTemplate* Definition);

	UFUNCTION(BlueprintPure, Category="Character")
	UFOLDCharacterInstance* FindCharacter(FGuid ID) const;

	UFUNCTION(BlueprintCallable, Category="Character")
	void ResetForNewGame() { Instances.Reset(); }

private:
	UPROPERTY(Transient)
	TMap<FGuid, TObjectPtr<UFOLDCharacterInstance>> Instances;
};
