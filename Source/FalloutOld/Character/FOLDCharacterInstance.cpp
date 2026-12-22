#include "Character/FOLDCharacterInstance.h"

#include "AbilitySystemComponent.h"
#include "Attributes/ActionPointsAttributeSet.h"
#include "Attributes/HealthAttributeSet.h"
#include "CharacterTemplate.h"

void UFOLDCharacterInstance::Capture(const UAbilitySystemComponent& ASC)
{
	Snapshot.MaxHealth = ASC.GetNumericAttributeBase(UHealthAttributeSet::GetMaxHealthAttribute());
	Snapshot.Health = ASC.GetNumericAttributeBase(UHealthAttributeSet::GetCurrentHealthAttribute());
	Snapshot.MaxActionPoints = ASC.GetNumericAttributeBase(UActionPointsAttributeSet::GetMaxPointsAttribute());
	Snapshot.ActionPoints = ASC.GetNumericAttributeBase(UActionPointsAttributeSet::GetCurrentPointsAttribute());
}

void UFOLDCharacterInstance::Apply(UAbilitySystemComponent& ASC) const
{
	ASC.SetNumericAttributeBase(UHealthAttributeSet::GetMaxHealthAttribute(), Snapshot.MaxHealth);
	ASC.SetNumericAttributeBase(UHealthAttributeSet::GetCurrentHealthAttribute(), Snapshot.Health);
	ASC.SetNumericAttributeBase(UActionPointsAttributeSet::GetMaxPointsAttribute(), Snapshot.MaxActionPoints);
	ASC.SetNumericAttributeBase(UActionPointsAttributeSet::GetCurrentPointsAttribute(), Snapshot.ActionPoints);
}

UFOLDCharacterInstance* UFOLDCharacterRegistry::FindCharacter(FGuid ID) const
{
	return Instances.FindRef(ID).Get();
}

UFOLDCharacterInstance* UFOLDCharacterRegistry::Resolve(FGuid ID, UCharacterTemplate* Definition)
{
	if (!ID.IsValid()) return nullptr;
	if (auto* Existing = FindCharacter(ID))
	{
		if (Definition && Existing->Definition != Definition)
		{
			UE_LOG(LogTemp, Error, TEXT("Conflicting character definitions for GUID %s"), *ID.ToString());
			return nullptr;
		}
		return Existing;
	}

	auto* Instance = NewObject<UFOLDCharacterInstance>(this);
	Instance->InstanceID = ID;
	Instance->Definition = Definition;
	if (Definition)
	{
		auto& State = Instance->Snapshot;
		State.Health = State.MaxHealth = FMath::Max(1, Definition->InitialHealth);
		State.ActionPoints = State.MaxActionPoints = FMath::Max(0, Definition->InitialActionPoints);
	}
	Instances.Add(ID, Instance);
	return Instance;
}
