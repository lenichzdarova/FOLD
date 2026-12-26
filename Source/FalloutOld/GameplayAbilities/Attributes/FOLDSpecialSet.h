#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "Rules/FOLDAttributes.h"
#include "FOLDSpecialSet.generated.h"

// Persistent SPECIAL is projected into GAS. Duration effects affect only the evaluated values.
UCLASS()
class FALLOUTOLD_API UFOLDSpecialSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	static void ApplyBase(UAbilitySystemComponent& ASC, const FFOLDAttributes& Base);
	FFOLDAttributes Read() const;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UFOLDSpecialSet, Strength)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(Strength)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UFOLDSpecialSet, Perception)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(Perception)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UFOLDSpecialSet, Endurance)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(Endurance)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UFOLDSpecialSet, Charisma)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(Charisma)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UFOLDSpecialSet, Intelligence)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(Intelligence)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UFOLDSpecialSet, Agility)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(Agility)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UFOLDSpecialSet, Luck)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(Luck)

protected:
	UPROPERTY(BlueprintReadOnly, Category="SPECIAL")
	FGameplayAttributeData Strength;

	UPROPERTY(BlueprintReadOnly, Category="SPECIAL")
	FGameplayAttributeData Perception;

	UPROPERTY(BlueprintReadOnly, Category="SPECIAL")
	FGameplayAttributeData Endurance;

	UPROPERTY(BlueprintReadOnly, Category="SPECIAL")
	FGameplayAttributeData Charisma;

	UPROPERTY(BlueprintReadOnly, Category="SPECIAL")
	FGameplayAttributeData Intelligence;

	UPROPERTY(BlueprintReadOnly, Category="SPECIAL")
	FGameplayAttributeData Agility;

	UPROPERTY(BlueprintReadOnly, Category="SPECIAL")
	FGameplayAttributeData Luck;
};
