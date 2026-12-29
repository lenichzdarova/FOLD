#include "GameplayAbilities/Abilities/FOLDGameplayAbilityCombat.h"

#include "Combat/FOLDCombatSubsystem.h"
#include "Core/FOLDGameplayTags.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "Engine/World.h"

UFOLDGameplayAbilityCombat::UFOLDGameplayAbilityCombat()
{
	SetAssetTags(FGameplayTagContainer(FOLDTags::Attack));
}

UFOLDGameplayAbilityUnarmedAttack::UFOLDGameplayAbilityUnarmedAttack()
{
	auto Tags = GetAssetTags();
	Tags.AddTag(FOLDTags::UnarmedAttack);
	SetAssetTags(Tags);
}

UFOLDGameplayAbilityWeaponAttack::UFOLDGameplayAbilityWeaponAttack()
{
	auto Tags = GetAssetTags();
	Tags.AddTag(FOLDTags::WeaponAttack);
	SetAssetTags(Tags);
}

bool UFOLDGameplayAbilityCombat::PrepareExecution(const FGameplayEventData* Event)
{
	auto* Source = Cast<AFOLDCharacter>(GetAvatarActorFromActorInfo());
	const auto* Command = Event ? Cast<UFOLDCombatCommand>(Event->OptionalObject.Get()) : nullptr;
	if (!Source || !Command || Command->GetOuter() != Source->Actions.Get()) return false;
	const auto* ASC = Cast<UFOLDAbilitySystemComponent>(Source->GetAbilitySystemComponent());
	const auto* Spec = ASC ? ASC->FindCombatSpec(Command->Choice) : nullptr;
	if (!Spec || Spec->Handle != GetCurrentAbilitySpecHandle()) return false;
	Pending = Command;
	return true;
}

void UFOLDGameplayAbilityCombat::ExecuteAbility()
{
	const auto* Command = Pending.Get();
	Pending.Reset();
	auto* Source = Cast<AFOLDCharacter>(GetAvatarActorFromActorInfo());
	auto* Combat = Source ? Source->GetWorld()->GetSubsystem<UFOLDCombatSubsystem>() : nullptr;
	const auto* ASC = Source ? Cast<UFOLDAbilitySystemComponent>(Source->GetAbilitySystemComponent()) : nullptr;
	const auto* Spec = ASC && Command ? ASC->FindCombatSpec(Command->Choice) : nullptr;
	if (Combat && Spec && Spec->Handle == GetCurrentAbilitySpecHandle())
		Command->Result = Combat->Execute(Source, Command->Target.Get(), Command->Choice);
	FinishExecution(Command && Command->Result == EFOLDActionResult::Success);
}
