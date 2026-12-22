#include "GameplayAbilities/FOLDAbilitySet.h"
#include "AbilitySystemComponent.h"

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
