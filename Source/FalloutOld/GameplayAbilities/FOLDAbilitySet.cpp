#include "GameplayAbilities/FOLDAbilitySet.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbility.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityCombat.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

bool UFOLDAbilitySet::ValidateConfiguration(FString& OutError) const
{
	OutError.Reset();
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		const auto& Type = Abilities[Index];
		if (!Type || Type->HasAnyClassFlags(CLASS_Abstract))
		{
			OutError = FString::Printf(TEXT("%s: Abilities[%d] requires a concrete ability"), *GetPathName(), Index);
			return false;
		}
		if (Type->IsChildOf(UFOLDGameplayAbilityAttack::StaticClass()))
		{
			OutError = FString::Printf(TEXT("%s: assign attack ability %s to a weapon or unarmed mode instead of an ability set"),
				*GetPathName(), *Type->GetName());
			return false;
		}
		const auto* Ability = Cast<UFOLDGameplayAbility>(Type->GetDefaultObject());
		if (Ability && !Ability->ValidateCosts(OutError)) return false;
	}
	return true;
}

#if WITH_EDITOR
EDataValidationResult UFOLDAbilitySet::IsDataValid(FDataValidationContext& Context) const
{
	const auto ParentResult = Super::IsDataValid(Context);
	FString Error;
	if (!ValidateConfiguration(Error))
	{
		Context.AddError(FText::FromString(Error));
		return EDataValidationResult::Invalid;
	}
	return CombineDataValidationResults(ParentResult, EDataValidationResult::Valid);
}
#endif
