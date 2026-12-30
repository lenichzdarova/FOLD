#pragma once

#include "UI/FOLDRetroCanvas.h"
#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Combat/FOLDAttackOptions.h"
#include "Combat/FOLDCombatPlan.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"

namespace FOLDRetro
{
	inline FString ItemName(const UFOLDItemInstance* Item)
	{
		const auto* Type = IsValid(Item) ? Cast<UFOLDItemDefinition>(Item->GetDefinition()) : nullptr;
		return Type ? Type->DisplayName.ToString() : TEXT("Без оружия");
	}

	inline FString HealthText(const AFOLDCharacter& Actor)
	{
		const auto* ASC = Actor.GetAbilitySystemComponent();
		return FString::Printf(TEXT("%.0f / %.0f"),ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute()),
			ASC->GetNumericAttribute(UFOLDHealthSet::GetMaxHealthAttribute()));
	}

	inline FName Body(const UFOLDRetroTheme* Theme, const AFOLDCharacter& Actor)
	{
		if (!Theme || !Actor.GetEntityInstance()) return TEXT("Unknown");
		const FName Face = Theme->Portrait(Actor.CharacterExtension->GetCharacterInstance());
		const auto* Figure = Theme->Bodies.Find(Face);
		return Figure ? *Figure : Face;
	}

	inline EFOLDCombatAction NextMode(const AFOLDCharacter& Actor, EFOLDCombatAction Current, bool bReload)
	{
		TArray<EFOLDCombatAction,TInlineAllocator<8>> Order;
		const FFOLDAttackOptions Options(Actor);
		for (auto* Entry : Options.Modes()) Order.AddUnique(Entry->Action);
		const auto* Weapon = UFOLDWeaponUserComponent::ActiveWeapon(Actor);
		if (bReload && Weapon && Weapon->Ammunition && Weapon->Capacity > 0) Order.Add(EFOLDCombatAction::Reload);
		return Order.IsEmpty() ? EFOLDCombatAction::Default : Order[(Order.Find(Current)+1)%Order.Num()];
	}
}
