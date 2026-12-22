#include "FOLDAbilitySystemComponent.h"
#include "Attributes/HealthAttributeSet.h"
#include "Attributes/ActionPointsAttributeSet.h"

void UFOLDAbilitySystemComponent::InitializeCharacter(AActor& Character)
{
	InitAbilityActorInfo(&Character, &Character);
	if (!GetSet<UHealthAttributeSet>()) AddAttributeSetSubobject(NewObject<UHealthAttributeSet>(&Character));
	if (!GetSet<UActionPointsAttributeSet>()) AddAttributeSetSubobject(NewObject<UActionPointsAttributeSet>(&Character));
}
