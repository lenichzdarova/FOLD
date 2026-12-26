#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"

void UFOLDActionPointSet::Refill(UAbilitySystemComponent& ASC)
{
	const auto* Points = ASC.GetSet<UFOLDActionPointSet>();
	if (Points) ASC.SetNumericAttributeBase(GetCurrentPointsAttribute(), Points->GetMaxPoints());
}

void UFOLDActionPointSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	if (Attribute == GetCurrentPointsAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxPoints());
	}
	else if (Attribute == GetMaxPointsAttribute())
	{
		NewValue = FMath::Max(0.f, NewValue);
	}
}

void UFOLDActionPointSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	// Clamp evaluated values without writing temporary modifiers back to the base.
	if (Attribute == GetCurrentPointsAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxPoints());
	}
	else if (Attribute == GetMaxPointsAttribute())
	{
		NewValue = FMath::Max(0.f, NewValue);
	}
}

void UFOLDActionPointSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);
	if (Attribute == GetMaxPointsAttribute() && CurrentPoints.GetBaseValue() > NewValue)
	{
		SetCurrentPoints(NewValue);
	}
}
