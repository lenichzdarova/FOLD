#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "GameFramework/Actor.h"

#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "Entities/FOLDEntityProvider.h"
#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDGameplayTags.h"
#include "Items/FOLDItem.h"

namespace
{
	UFOLDCharacterInstance* CharacterForCost(const UAbilitySystemComponent& ASC)
	{
		return Cast<UFOLDCharacterInstance>(IFOLDEntityProvider::Find(ASC.GetAvatarActor()));
	}
}

bool UFOLDAbilityCostActionPoints::Accumulate(FFOLDCostPlan& Plan) const
{
	if (Amount <= 0 || Plan.ActionPoints < 0 || Plan.ActionPoints > MAX_int32 - Amount) return false;
	Plan.ActionPoints += Amount;
	return true;
}

bool UFOLDAbilityCostInventoryItem::Accumulate(FFOLDCostPlan& Plan) const
{
	if (!IsValid(Item.Get()) || Amount <= 0) return false;
	int64& Total = Plan.Items.FindOrAdd(Item.Get());
	if (Total < 0 || Total > MAX_int64 - Amount) return false;
	Total += Amount;
	return true;
}

bool UFOLDAbilityCostAmmo::Accumulate(FFOLDCostPlan& Plan) const
{
	return Item && Item->bAmmunition && Super::Accumulate(Plan);
}

bool FFOLDCostPlan::CanAffordItems(const UFOLDCharacterInstance* Character, FGameplayTagContainer* Failures) const
{
	for (const auto& Entry : Items)
	{
		if (!IsValid(Character) || !Character->Inventory->CanConsume(Entry.Key, Entry.Value))
		{
			if (Failures) Failures->AddTag(IsValid(Entry.Key) && Entry.Key->bAmmunition ? FOLDTags::CostAmmo.GetTag() : FOLDTags::CostItem.GetTag());
			return false;
		}
	}
	return true;
}

bool FFOLDCostPlan::SupportsCostEffect(const UGameplayEffect* Effect)
{
	if (!Effect) return true;
	for (const auto& Modifier : Effect->Modifiers)
	{
		if (Modifier.Attribute == UFOLDActionPointSet::GetCurrentPointsAttribute()) return false;
	}
	return true;
}

int32 FFOLDCostPlan::AvailableActionPoints(const UAbilitySystemComponent& ASC)
{
	const auto* Set = ASC.GetSet<UFOLDActionPointSet>();
	if (!Set) return 0;
	const float Base = ASC.GetNumericAttributeBase(UFOLDActionPointSet::GetCurrentPointsAttribute());
	const float Current = Set->GetCurrentPoints();
	if (!FMath::IsFinite(Base) || !FMath::IsFinite(Current)) return 0;
	return FMath::FloorToInt32(FMath::Clamp(static_cast<double>(FMath::Min(Current, Base)), 0., double(MAX_int32)));
}

bool FFOLDCostPlan::CanAfford(const UAbilitySystemComponent& ASC, FGameplayTagContainer* Failures) const
{
	if (ActionPoints < 0 || (ActionPoints > 0 && ActionPoints > AvailableActionPoints(ASC)))
	{
		if (Failures) Failures->AddTag(FOLDTags::CostAP);
		return false;
	}
	return Items.IsEmpty() || CanAffordItems(CharacterForCost(ASC), Failures);
}

bool FFOLDCostPlan::TrySpend(UAbilitySystemComponent& ASC) const
{
	if (!CanAfford(ASC)) return false;
	if (!Items.IsEmpty())
	{
		auto* Character = CharacterForCost(ASC);
		for (const auto& Entry : Items)
		{
			// All item conditions were checked against the inventory before any cost was paid.
			Character->Inventory->Debit(Entry.Key, Entry.Value);
		}
	}
	if (ActionPoints > 0)
	{
		ASC.ApplyModToAttribute(UFOLDActionPointSet::GetCurrentPointsAttribute(),
			EGameplayModOp::Additive, -static_cast<float>(ActionPoints));
	}
	return true;
}

bool FFOLDCostPlan::TrySpendForAction(UAbilitySystemComponent& ASC, int32 Points, TFunctionRef<bool()> Apply)
{
	if (Points <= 0 || !FFOLDCostPlan(Points).TrySpend(ASC)) return false;
	if (IsValid(&ASC) && Apply()) return true;
	if (IsValid(&ASC))
	{
		ASC.ApplyModToAttribute(UFOLDActionPointSet::GetCurrentPointsAttribute(),
			EGameplayModOp::Additive, static_cast<float>(Points));
	}
	return false;
}
