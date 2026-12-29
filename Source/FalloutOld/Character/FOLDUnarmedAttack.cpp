#include "Character/FOLDUnarmedAttack.h"

#include "Combat/FOLDCombatRules.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Character/FOLDCharacterInstance.h"

bool UFOLDUnarmedAttackFragment::ValidateOwner(const UFOLDEntityDefinition& Definition, FString& Error) const
{
	if (Definition.FindFragment(StaticClass()) != this)
	{
		Error = TEXT("Only one Unarmed attack mode is allowed.");
		return false;
	}
	if (!UFOLDCharacterFeaturesFragment::Includes(Definition, UFOLDUnarmedAttackComponent::StaticClass()))
	{
		Error = TEXT("Unarmed attack mode requires the Unarmed attack component.");
		return false;
	}
	if (Mode.Action != EFOLDCombatAction::Unarmed || !Mode.IsValid())
	{
		Error = TEXT("Choose a valid Unarmed mode with a skill, positive cost and range, and valid damage and conditions.");
		return false;
	}
	return true;
}

const FFOLDAttackMode* UFOLDUnarmedAttackComponent::ModeFor(const AFOLDCharacter& Actor)
{
	const auto* Instance = Actor.CharacterExtension->GetCharacterInstance();
	if (!Instance || Instance->Inventory->Gear().Weapon()
		|| !UFOLDCharacterFeaturesFragment::HasFeature(Actor, StaticClass())) return nullptr;
	const auto* Definition = Instance->GetDefinition();
	const auto* Override = Definition ? Cast<UFOLDUnarmedAttackFragment>(
		Definition->FindFragment(UFOLDUnarmedAttackFragment::StaticClass())) : nullptr;
	const auto& Mode = Override ? Override->Mode : GetDefault<UFOLDCombatRules>()->Unarmed;
	return Mode.Action == EFOLDCombatAction::Unarmed && Mode.IsValid() ? &Mode : nullptr;
}
