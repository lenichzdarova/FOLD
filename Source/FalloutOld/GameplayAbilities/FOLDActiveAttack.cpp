#include "GameplayAbilities/FOLDAbilitySystemComponent.h"

#include "Character/FOLDCharacterInstance.h"
#include "Combat/FOLDAttackOptions.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityCombat.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDInventory.h"

namespace
{
	bool MatchesAttack(const FGameplayAbilitySpec* Spec, const FFOLDAttackOptions& Options)
	{
		return Spec && Spec->Ability && !Spec->PendingRemove && !Spec->RemoveAfterActivation
			&& Spec->Ability->GetClass() == Options.Ability().Get() && Spec->SourceObject.Get() == Options.Source();
	}
}

void UFOLDAbilitySystemComponent::BindAttacks(UFOLDInventory* Inventory)
{
	if (auto* Previous = AttackInventory.Get()) Previous->OnActiveHandChanged().RemoveAll(this);
	AttackInventory = Inventory;
	if (!Inventory)
	{
		RemoveAttack();
		return;
	}
	Inventory->OnActiveHandChanged().AddUObject(this, &ThisClass::RefreshAttack);
	RefreshAttack();
}

void UFOLDAbilitySystemComponent::RemoveAttack()
{
	const auto Previous = AttackHandle;
	AttackHandle = {};
	if (!Previous.IsValid()) return;

	// Throwing consumes the source while its ability is still executing. Let that activation finish.
	const auto* Spec = FindAbilitySpecFromHandle(Previous);
	if (Spec && Spec->IsActive()) SetRemoveAbilityOnEnd(Previous);
	else ClearAbility(Previous); // Also removes a queued GiveAbility under a GAS list lock.
}

void UFOLDAbilitySystemComponent::RefreshAttack()
{
	if (!AttackInventory.IsValid()) return;
	auto* Actor = Cast<AFOLDCharacter>(GetAvatarActor());
	const auto* Instance = Actor ? Actor->CharacterExtension->GetCharacterInstance() : nullptr;
	if (!Instance || Instance->Inventory != AttackInventory.Get() || Actor->IsActorBeingDestroyed())
	{
		RemoveAttack();
		return;
	}
	const FFOLDAttackOptions Options(*Actor);
	if (AttackHandle.IsValid())
	{
		const auto* Previous = FindAbilitySpecFromHandle(AttackHandle, EConsiderPending::PendingAdd);
		if (!Options.Modes().IsEmpty() && MatchesAttack(Previous, Options)) return;
		RemoveAttack();
		// Revocation can trigger another hand change or detach the avatar. Read its current state.
		if (!AttackHandle.IsValid() && IsValid(this)) RefreshAttack();
		return;
	}
	const auto Type = Options.Ability();
	if (Options.Modes().IsEmpty() || !Type || Type->HasAnyClassFlags(CLASS_Abstract) || !IsValid(Options.Source())) return;
	const FGameplayAbilitySpec Spec(Type, 1, INDEX_NONE, Options.Source());
	// Publish before callbacks. A nested unequip must be able to revoke exactly this grant.
	AttackHandle = Spec.Handle;
	if (!GiveAbility(Spec).IsValid() && AttackHandle == Spec.Handle) AttackHandle = {};
}

const FGameplayAbilitySpec* UFOLDAbilitySystemComponent::FindCombatSpec(const FFOLDCombatChoice& Choice) const
{
	if (!Choice.IsAttack()) return FindAbilitySpecFromClass(UFOLDGameplayAbilityCombat::StaticClass());
	const auto* Actor = Cast<AFOLDCharacter>(GetAvatarActor());
	if (!Actor || !AttackInventory.IsValid() || !AttackHandle.IsValid()) return nullptr;
	const auto* Spec = FindAbilitySpecFromHandle(AttackHandle);
	const FFOLDAttackOptions Options(*Actor);
	return MatchesAttack(Spec, Options) && Options.Find(Choice.Action) ? Spec : nullptr;
}
