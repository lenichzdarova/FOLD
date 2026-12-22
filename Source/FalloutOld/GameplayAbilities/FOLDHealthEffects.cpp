#include "GameplayAbilities/FOLDHealthEffects.h"

#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "Core/FOLDGameplayTags.h"

namespace
{
	void ModifyHealth(const FGameplayEffectCustomExecutionParameters& Parameters,
		FGameplayEffectCustomExecutionOutput& Output, FGameplayTag Tag, float Sign)
	{
		const float Amount = Parameters.GetOwningSpec().GetSetByCallerMagnitude(Tag, false, 0.f);
		if (!FMath::IsFinite(Amount) || Amount <= 0.f) return;
		Output.AddOutputModifier(FGameplayModifierEvaluatedData(
			UFOLDHealthSet::GetCurrentHealthAttribute(), EGameplayModOp::Additive, Sign * Amount));
	}
}

void UFOLDDamageExecution::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& Parameters,
	FGameplayEffectCustomExecutionOutput& Output) const
{
	ModifyHealth(Parameters, Output, FOLDTags::Damage, -1.f);
}

void UFOLDHealingExecution::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& Parameters,
	FGameplayEffectCustomExecutionOutput& Output) const
{
	ModifyHealth(Parameters, Output, FOLDTags::Healing, 1.f);
}

UFOLDDamageEffect::UFOLDDamageEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Executions.AddDefaulted_GetRef().CalculationClass = UFOLDDamageExecution::StaticClass();
}

UFOLDHealingEffect::UFOLDHealingEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Executions.AddDefaulted_GetRef().CalculationClass = UFOLDHealingExecution::StaticClass();
}
