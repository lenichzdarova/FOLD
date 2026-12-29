#pragma once

#include "CoreMinimal.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Combat/FOLDCombatTypes.h"
#include "FOLDUnarmedAttack.generated.h"

class UFOLDGameplayAbilityUnarmedAttack;

// Optional override on a character definition. Without it, use the project's combat rules.
UCLASS(meta=(DisplayName="Unarmed attack mode"))
class FALLOUTOLD_API UFOLDUnarmedAttackFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Combat", meta=(AllowAbstract="false"))
	TSubclassOf<UFOLDGameplayAbilityUnarmedAttack> AttackAbility;

	UPROPERTY(EditDefaultsOnly, Category="Combat")
	FFOLDAttackMode Mode;

	virtual bool ValidateOwner(const UFOLDEntityDefinition& Definition, FString& Error) const override;
};

UCLASS(meta=(DisplayName="Unarmed attack"))
class FALLOUTOLD_API UFOLDUnarmedAttackComponent : public UFOLDCharacterFeatureComponent
{
	GENERATED_BODY()

public:
	static const FFOLDAttackMode* ModeFor(const AFOLDCharacter& Actor);
};
