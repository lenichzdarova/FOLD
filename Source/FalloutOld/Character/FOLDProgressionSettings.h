#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Character/FOLDProgression.h"
#include "FOLDProgressionSettings.generated.h"

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDSpecialValues
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SPECIAL")
	int32 Strength = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SPECIAL")
	int32 Perception = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SPECIAL")
	int32 Endurance = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SPECIAL")
	int32 Charisma = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SPECIAL")
	int32 Intelligence = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SPECIAL")
	int32 Agility = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="SPECIAL")
	int32 Luck = 0;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDStatFormula : public FFOLDSpecialValues
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Formula")
	int32 Offset = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Formula", meta=(ClampMin="1"))
	int32 Divisor = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Formula")
	int32 Minimum = 0;

	int32 Evaluate(const FFOLDAttributes& Stats) const;
};

USTRUCT()
struct FALLOUTOLD_API FFOLDSkillFormula : public FFOLDStatFormula
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Skill", meta=(Categories="Character.Skills"))
	FGameplayTag Skill;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDCharacterStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Character")
	FFOLDAttributes Attributes;

	UPROPERTY(BlueprintReadOnly, Category="Character")
	TMap<FGameplayTag, int32> Skills;

	UPROPERTY(BlueprintReadOnly, Category="Derived")
	int32 StartingHealth = 0;

	UPROPERTY(BlueprintReadOnly, Category="Derived")
	int32 ActionPoints = 0;

	UPROPERTY(BlueprintReadOnly, Category="Derived")
	int32 Sequence = 0;

	UPROPERTY(BlueprintReadOnly, Category="Derived")
	int32 ArmorClass = 0;

	UPROPERTY(BlueprintReadOnly, Category="Derived")
	int32 MeleeDamage = 0;

	UPROPERTY(BlueprintReadOnly, Category="Derived")
	int32 CarryWeight = 0;

	UPROPERTY(BlueprintReadOnly, Category="Derived")
	int32 HealingRate = 0;

	UPROPERTY(BlueprintReadOnly, Category="Derived")
	int32 PoisonResistance = 0;

	UPROPERTY(BlueprintReadOnly, Category="Derived")
	int32 RadiationResistance = 0;

	UPROPERTY(BlueprintReadOnly, Category="Derived")
	int32 CriticalChance = 0;

	UPROPERTY(BlueprintReadOnly, Category="Derived")
	int32 CompanionLimit = 0;
};

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="FOLD Character Progression"))
class FALLOUTOLD_API UFOLDProgressionSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category="Advancement")
	FFOLDAdvancement Advancement;

	UPROPERTY(Config, EditAnywhere, Category="Skills", meta=(TitleProperty="Skill"))
	TArray<FFOLDSkillFormula> Skills;

	UPROPERTY(Config, EditAnywhere, Category="Derived")
	FFOLDStatFormula StartingHealth;

	UPROPERTY(Config, EditAnywhere, Category="Derived")
	FFOLDStatFormula ActionPoints;

	UPROPERTY(Config, EditAnywhere, Category="Derived")
	FFOLDStatFormula Sequence;

	UPROPERTY(Config, EditAnywhere, Category="Derived")
	FFOLDStatFormula ArmorClass;

	UPROPERTY(Config, EditAnywhere, Category="Derived")
	FFOLDStatFormula MeleeDamage;

	UPROPERTY(Config, EditAnywhere, Category="Derived")
	FFOLDStatFormula CarryWeight;

	UPROPERTY(Config, EditAnywhere, Category="Derived")
	FFOLDStatFormula HealingRate;

	UPROPERTY(Config, EditAnywhere, Category="Derived")
	FFOLDStatFormula PoisonResistance;

	UPROPERTY(Config, EditAnywhere, Category="Derived")
	FFOLDStatFormula RadiationResistance;

	UPROPERTY(Config, EditAnywhere, Category="Derived")
	FFOLDStatFormula CriticalChance;

	UPROPERTY(Config, EditAnywhere, Category="Derived")
	FFOLDStatFormula CompanionLimit;

	bool Initialize(FFOLDProgression& Sheet) const;
	FFOLDCharacterStats Evaluate(const FFOLDProgression& Sheet, const FFOLDAttributes& Effective) const;
};
