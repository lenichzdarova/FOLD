#include "GameplayAbilities/Attributes/FOLDSpecialSet.h"

void UFOLDSpecialSet::ApplyBase(UAbilitySystemComponent& ASC, const FFOLDAttributes& Base)
{
	if (!ASC.GetSet<UFOLDSpecialSet>()) return;
	ASC.SetNumericAttributeBase(GetStrengthAttribute(), Base.Strength);
	ASC.SetNumericAttributeBase(GetPerceptionAttribute(), Base.Perception);
	ASC.SetNumericAttributeBase(GetEnduranceAttribute(), Base.Endurance);
	ASC.SetNumericAttributeBase(GetCharismaAttribute(), Base.Charisma);
	ASC.SetNumericAttributeBase(GetIntelligenceAttribute(), Base.Intelligence);
	ASC.SetNumericAttributeBase(GetAgilityAttribute(), Base.Agility);
	ASC.SetNumericAttributeBase(GetLuckAttribute(), Base.Luck);
}

void UFOLDSpecialSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	NewValue = FMath::IsFinite(NewValue) ? FMath::Clamp(NewValue, 1.f, 10.f) : 1.f;
}

FFOLDAttributes UFOLDSpecialSet::Read() const
{
	FFOLDAttributes Result;
	Result.Strength = FMath::FloorToInt(GetStrength());
	Result.Perception = FMath::FloorToInt(GetPerception());
	Result.Endurance = FMath::FloorToInt(GetEndurance());
	Result.Charisma = FMath::FloorToInt(GetCharisma());
	Result.Intelligence = FMath::FloorToInt(GetIntelligence());
	Result.Agility = FMath::FloorToInt(GetAgility());
	Result.Luck = FMath::FloorToInt(GetLuck());
	return Result;
}
