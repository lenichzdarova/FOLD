#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "FOLDActionPointSet.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDActionPointSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UFOLDActionPointSet, CurrentPoints)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(CurrentPoints)
	GAMEPLAYATTRIBUTE_VALUE_SETTER(CurrentPoints)
	GAMEPLAYATTRIBUTE_VALUE_INITTER(CurrentPoints)

	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UFOLDActionPointSet, MaxPoints)
	GAMEPLAYATTRIBUTE_VALUE_GETTER(MaxPoints)
	GAMEPLAYATTRIBUTE_VALUE_SETTER(MaxPoints)
	GAMEPLAYATTRIBUTE_VALUE_INITTER(MaxPoints)

	// The turn budget includes active modifiers to the maximum.
	static void Refill(UAbilitySystemComponent& ASC);

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;

protected:
	UPROPERTY(BlueprintReadOnly, Category="Attributes")
	FGameplayAttributeData CurrentPoints;

	UPROPERTY(BlueprintReadOnly, Category="Attributes")
	FGameplayAttributeData MaxPoints;
};
