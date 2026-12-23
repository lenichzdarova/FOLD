#include "GameplayAbilities/FOLDAbilitySet.h"
#include "AbilitySystemComponent.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

void FFOLDGrantedAbilities::Revoke(UAbilitySystemComponent& ASC)
{
	TArray<FGameplayAbilitySpecHandle> Removing = MoveTemp(Handles);
	for (const auto& Handle : Removing) ASC.ClearAbility(Handle);
}

void UFOLDAbilitySet::GrantUnique(UAbilitySystemComponent& ASC, TSubclassOf<UGameplayAbility> Type,
	FFOLDGrantedAbilities& OutGrants)
{
	if (!Type || Type->HasAnyClassFlags(CLASS_Abstract) || ASC.FindAbilitySpecFromClass(Type)) return;
	const auto Handle = ASC.GiveAbility(FGameplayAbilitySpec(Type, 1));
	if (Handle.IsValid()) OutGrants.Handles.Add(Handle);
}

void UFOLDAbilitySet::Grant(UAbilitySystemComponent& ASC, FFOLDGrantedAbilities& OutGrants) const
{
	for (const auto& Type : Abilities) GrantUnique(ASC, Type, OutGrants);
}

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
