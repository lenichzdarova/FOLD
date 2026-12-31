#pragma once

#include "CoreMinimal.h"
#include "Combat/FOLDCombatTypes.h"
#include "Entities/FOLDEntity.h"
#include "FOLDItemFragments.generated.h"

class UFOLDItemDefinition;
class UFOLDAbilitySet;
class UFOLDGameplayAbilityWeaponAttack;

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDProtection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Armor")
	int32 Threshold = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Armor")
	int32 Resistance = 0;
};

UCLASS(meta=(DisplayName="Key"))
class FALLOUTOLD_API UFOLDKeyFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	// This permission substitutes for the physical key on locks using this definition.
	UPROPERTY(EditDefaultsOnly, Category="Access")
	FGameplayTag Permission;
};

UCLASS(meta=(DisplayName="Equipment"))
class FALLOUTOLD_API UFOLDEquipmentFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Equipment")
	FGameplayTagContainer Slots;
};

UCLASS(meta=(DisplayName="GrantedAbilities"))
class FALLOUTOLD_API UFOLDGrantedAbilitiesFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="GrantedAbilities")
	TObjectPtr<UFOLDAbilitySet> Set;
};

UCLASS(meta=(DisplayName="Weapon"))
class FALLOUTOLD_API UFOLDWeaponFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	// Optional specialization. The native weapon ability also supports existing items.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon", meta=(AllowAbstract="false"))
	TSubclassOf<UFOLDGameplayAbilityWeaponAttack> AttackAbility;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon")
	TArray<FFOLDAttackMode> Modes;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<UFOLDItemDefinition> Ammunition;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon")
	int32 Capacity = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon")
	int32 ReloadCost = 2;
};

UCLASS(meta=(DisplayName="Ammunition"))
class FALLOUTOLD_API UFOLDAmmunitionFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ammunition")
	int32 ArmorAdjustment = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ammunition")
	int32 ResistanceAdjustment = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ammunition")
	int32 DamagePercent = 100;
};

UCLASS(meta=(DisplayName="Armor"))
class FALLOUTOLD_API UFOLDArmorFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Armor")
	int32 ArmorClass = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Armor")
	TMap<FGameplayTag, FFOLDProtection> Protection;
};

UCLASS(meta=(DisplayName="Consumable"))
class FALLOUTOLD_API UFOLDConsumableFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Consumable")
	int32 Cost = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Consumable")
	int32 Healing = 0;

	// Other recipients are opt-in. Antidotes and scripted items keep their original scope.
	UPROPERTY(EditDefaultsOnly, Category="Consumable")
	bool bTreatOthers = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Consumable")
	TArray<EFOLDConditionType> Cures;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Consumable")
	TArray<FFOLDConditionState> Conditions;
};
