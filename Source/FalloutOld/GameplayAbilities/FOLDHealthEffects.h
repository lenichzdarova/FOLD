#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameplayEffectExecutionCalculation.h"
#include "FOLDHealthEffects.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDDamageExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& Parameters,
		FGameplayEffectCustomExecutionOutput& Output) const override;
};

UCLASS()
class FALLOUTOLD_API UFOLDHealingExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& Parameters,
		FGameplayEffectCustomExecutionOutput& Output) const override;
};

UCLASS()
class FALLOUTOLD_API UFOLDDamageEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UFOLDDamageEffect();
};

UCLASS()
class FALLOUTOLD_API UFOLDHealingEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UFOLDHealingEffect();
};
