#include "Combat/FOLDAttackOptions.h"

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDUnarmedAttack.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityCombat.h"
#include "Items/FOLDInventory.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"

FFOLDAttackOptions::FFOLDAttackOptions(const AFOLDCharacter& Actor)
{
	auto* Instance = Actor.CharacterExtension->GetCharacterInstance();
	if (!Instance) return;
	auto* Held = Instance->Inventory->Gear().Weapon();
	if (!Held)
	{
		const auto* Unarmed = UFOLDUnarmedAttackComponent::ModeFor(Actor);
		if (!Unarmed) return;
		const auto* Definition = Instance->GetDefinition();
		const auto* Override = Definition ? Cast<UFOLDUnarmedAttackFragment>(
			Definition->FindFragment(UFOLDUnarmedAttackFragment::StaticClass())) : nullptr;
		AttackAbility = Override && Override->AttackAbility ? Override->AttackAbility.Get()
			: UFOLDGameplayAbilityUnarmedAttack::StaticClass();
		AbilitySource = Instance;
		DefaultMode = Unarmed;
		Available.Add(Unarmed);
		return;
	}
	const auto* Weapon = UFOLDWeaponUserComponent::ActiveWeapon(Actor);
	if (!Weapon) return;
	AttackAbility = Weapon->AttackAbility ? Weapon->AttackAbility.Get() : UFOLDGameplayAbilityWeaponAttack::StaticClass();
	AbilitySource = Held;
	for (const auto& Mode : Weapon->Modes)
	{
		// A weapon cannot supply the character's intrinsic attack or shadow another mode.
		if (Mode.Action == EFOLDCombatAction::Unarmed || !Mode.IsValid() || Find(Mode.Action)) continue;
		Available.Add(&Mode);
		if (!DefaultMode) DefaultMode = &Mode;
	}
}

const FFOLDAttackMode* FFOLDAttackOptions::Find(EFOLDCombatAction Action) const
{
	if (Action == EFOLDCombatAction::Default) return DefaultMode;
	for (const auto* Mode : Available)
		if (Mode->Action == Action) return Mode;
	return nullptr;
}
