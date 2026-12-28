#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Combat/FOLDCombatTypes.h"
#include "Combat/FOLDCombatMath.h"
#include "FOLDCombatRules.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDCombatFormula : public UObject
{
	GENERATED_BODY()

public:
	virtual int32 Chance(const FOLDCombat::FFactors& Input, const FOLDCombat::FWeights& Rules) const;
	virtual FOLDCombat::FOutcome Resolve(const FOLDCombat::FFactors& Input, const FOLDCombat::FWeights& Rules,
		int32 HitRoll, int32 CriticalRoll, int32 Damage) const;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDTargetZone
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	int32 Penalty = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	int32 CriticalBonus = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat")
	TArray<FFOLDConditionState> OnCritical;
};

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="FOLD Combat"))
class FALLOUTOLD_API UFOLDCombatRules : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }
	FOLDCombat::FWeights Weights() const;
	const UFOLDCombatFormula& Calculator() const;

	UPROPERTY(Config, EditAnywhere, Category="Turns")
	float DecisionInterval = 0.25f;

	UPROPERTY(Config, EditAnywhere, Category="Turns")
	float ActionTimeout = 15.f;

	UPROPERTY(Config, EditAnywhere, Category="Turns")
	int32 MaxDecisions = 32;

	UPROPERTY(Config, EditAnywhere, Category="Turns")
	int32 HistoryLimit = 64;

	UPROPERTY(Config, EditAnywhere, Category="Turns")
	int32 SwitchCost = 1;

	UPROPERTY(Config, EditAnywhere, Category="Turns")
	int32 EquipCost = 2;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	TSubclassOf<UFOLDCombatFormula> Formula;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	FFOLDAttackMode Unarmed;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	TMap<EFOLDBodyPart, FFOLDTargetZone> Zones;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	TMap<FGameplayTag, int32> AccuracyPerRank;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	int32 MinimumChance = 5;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	int32 MaximumChance = 95;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	int32 DistancePenalty = 4;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	int32 StrengthPenalty = 10;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	int32 CriticalPercent = 200;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	int32 FailureRisk = 10;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	int32 FumbleDamage = 1;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	int32 BlindPenalty = 50;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	int32 ArmPenalty = 20;

	UPROPERTY(Config, EditAnywhere, Category="Combat")
	int32 LegCost = 1;
};
