#pragma once

#include "CoreMinimal.h"
#include "Character/FOLDCharacterIdentity.h"
#include "Character/FOLDProgressionSettings.h"
#include "Items/FOLDInventory.h"
#include "Entities/FOLDEntity.h"
#include "Combat/FOLDCombatTypes.h"
#include "FOLDCharacterInstance.generated.h"

class UFOLDPerkCatalog;
class UFOLDItemInstance;
class UFOLDItemDefinition;
class UAbilitySystemComponent;

USTRUCT()
struct FALLOUTOLD_API FFOLDTreatmentWindow
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	int64 ResetAt = 0;

	UPROPERTY(SaveGame)
	int32 Attempts = 0;

	int32 Left(int64 Now, int32 Limit) const { return FMath::Max(0, Limit - (Now < ResetAt ? Attempts : 0)); }
	bool Record(int64 Now, int32 Limit, int32 Interval)
	{
		if (Now < 0 || Interval <= 0 || Now > MAX_int64 - Interval || !Left(Now, Limit)) return false;
		if (Now >= ResetAt)
		{
			ResetAt = Now + Interval;
			Attempts = 0;
		}
		++Attempts;
		return true;
	}
};

// Base values only. Active modifiers belong to GAS, not this snapshot.
USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDCharacterState
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Character")
	float Health = 30.f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Character")
	FFOLDIndividual Individual;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Character")
	TArray<FFOLDConditionState> Conditions;

	// The enclosing record is the patient. Changing the treating actor cannot refresh this window.
	UPROPERTY(SaveGame)
	TMap<FGameplayTag, FFOLDTreatmentWindow> Treatment;

	UPROPERTY(SaveGame)
	bool bRewardClaimed = false;

	UPROPERTY(SaveGame)
	bool bCreated = false;

	UPROPERTY(SaveGame)
	FVector Home = FVector::ZeroVector;

	UPROPERTY(SaveGame)
	bool bHasHome = false;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Character")
	float MaxHealth = 30.f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Character")
	float ActionPoints = 7.f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Character")
	float MaxActionPoints = 7.f;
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

	UFOLDCharacterInstance();

	UPROPERTY(BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDInventory> Inventory;

	UPROPERTY(BlueprintReadOnly, Category="Character")
	FFOLDProgression Progression;

	UFUNCTION(BlueprintCallable, Category="Progression")
	bool GainExperience(int32 Amount);

	UFUNCTION(BlueprintPure, Category="Progression")
	FFOLDCharacterStats ReadStats() const;

	UFUNCTION(BlueprintPure, Category="Character")
	FText DisplayName() const;

	UFUNCTION(BlueprintPure, Category="Character")
	FFOLDCharacterIdentity Identity() const;

	UFUNCTION(BlueprintPure, Category="Character")
	FFOLDCharacterAppearance Appearance() const;

	UFUNCTION(BlueprintPure, Category="Character")
	FGameplayTagContainer Traits() const;

	int32 CreationBudget() const;
	bool FinalizeCreation(const FFOLDCharacterDraft& Draft);
	static FFOLDCharacterStats Calculate(const FFOLDProgression& Sheet, const UFOLDPerkCatalog* Catalog,
		const FGameplayTagContainer& Selected, const UAbilitySystemComponent* ASC = nullptr);

	UFUNCTION(BlueprintPure, Category="Progression")
	int32 TrainingPrice(FGameplayTag Skill) const { return Progression.TrainingPrice(Skill); }

	UFUNCTION(BlueprintPure, Category="Progression")
	int32 AvailablePerks() const { return Progression.AvailablePerks(); }

	UFUNCTION(BlueprintPure, Category="Progression")
	bool CanLearnPerk(FGameplayTag Perk) const;

	UFUNCTION(BlueprintCallable, Category="Progression")
	bool Train(FGameplayTag Skill) { return Progression.Train(Skill); }

	UFUNCTION(BlueprintCallable, Category="Progression")
	bool LearnPerk(FGameplayTag Perk);

private:
	friend struct FFOLDDialogueBridge;
	void CommitExperience(FFOLDProgression&& Updated);
	FFOLDCharacterStats EvaluateStats(const UAbilitySystemComponent* ASC) const;
	UAbilitySystemComponent* FindLiveASC() const;
};
