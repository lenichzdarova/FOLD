#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "FOLDCombatTypes.generated.h"

class UFOLDItemInstance;

UENUM(BlueprintType)
enum class EFOLDCombatAction : uint8 { Default, Unarmed, Melee, Shot, Burst, Aimed, Throw, Reload, Use, SwitchHand, Equip, Unequip };

UENUM(BlueprintType)
enum class EFOLDBodyPart : uint8 { Torso, Head, Eyes, LeftArm, RightArm, LeftLeg, RightLeg, Groin };

UENUM(BlueprintType)
enum class EFOLDConditionType : uint8 { Unconscious, Poison, Radiation, Addiction, Blind, Crippled };

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDConditionState
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Health")
	EFOLDConditionType Type = EFOLDConditionType::Poison;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Health")
	EFOLDBodyPart Part = EFOLDBodyPart::Torso;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Health")
	int32 Severity = 1;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category="Health")
	int32 RemainingTurns = -1;

	bool IsValid() const
	{
		return Severity > 0 && Severity <= 100 && (RemainingTurns == -1 || RemainingTurns > 0)
			&& Type <= EFOLDConditionType::Crippled && Part <= EFOLDBodyPart::Groin
			&& (Type != EFOLDConditionType::Unconscious || RemainingTurns > 0);
	}
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDCombatChoice
{
	GENERATED_BODY()

	bool IsAttack() const { return Action <= EFOLDCombatAction::Throw; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	EFOLDCombatAction Action = EFOLDCombatAction::Default;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	EFOLDBodyPart Part = EFOLDBodyPart::Torso;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	TObjectPtr<UFOLDItemInstance> Item;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	FGameplayTag Slot;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDAttackMode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	EFOLDCombatAction Action = EFOLDCombatAction::Unarmed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	FGameplayTag Skill;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	FGameplayTag DamageType;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	int32 Cost = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	float RangeInCells = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	int32 Projectiles = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	int32 MinDamage = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	int32 MaxDamage = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	int32 Accuracy = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	int32 RequiredStrength = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	TArray<FFOLDConditionState> OnHit;

	bool IsValid() const
	{
		return Action >= EFOLDCombatAction::Unarmed && Action <= EFOLDCombatAction::Throw
			&& Skill.IsValid() && Cost > 0 && MinDamage >= 0 && MaxDamage >= MinDamage && MaxDamage <= 100000
			&& FMath::IsWithinInclusive(Projectiles, 1, 100) && FMath::IsFinite(RangeInCells) && RangeInCells > 0.f
			&& !OnHit.ContainsByPredicate([](const FFOLDConditionState& State) { return !State.IsValid(); });
	}
};
