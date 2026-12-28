#include "GameplayAbilities/Abilities/FOLDGameplayAbilityCombat.h"

#include "Combat/FOLDCombatSubsystem.h"
#include "Core/FOLDGameplayTags.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Engine/World.h"

UFOLDGameplayAbilityCombat::UFOLDGameplayAbilityCombat()
{
	SetAssetTags(FGameplayTagContainer(FOLDTags::Attack));
}

bool UFOLDGameplayAbilityCombat::PrepareExecution(const FGameplayEventData* Event)
{
	auto* Source = Cast<AFOLDCharacter>(GetAvatarActorFromActorInfo());
	const auto* Command = Event ? Cast<UFOLDCombatCommand>(Event->OptionalObject.Get()) : nullptr;
	if (!Source || !Command || Command->GetOuter() != Source->Actions.Get()) return false;
	Pending = Command;
	return true;
}

void UFOLDGameplayAbilityCombat::ExecuteAbility()
{
	const auto* Command = Pending.Get();
	Pending.Reset();
	auto* Source = Cast<AFOLDCharacter>(GetAvatarActorFromActorInfo());
	auto* Combat = Source ? Source->GetWorld()->GetSubsystem<UFOLDCombatSubsystem>() : nullptr;
	if (Combat && Command) Command->Result = Combat->Execute(Source, Command->Target.Get(), Command->Choice);
	FinishExecution(Command && Command->Result == EFOLDActionResult::Success);
}
