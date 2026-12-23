#include "Mechanics/Interaction/InteractableActorComponent.h"

#include "Core/FOLDGameplayTags.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayAbilities/Abilities/FOLDInteractionAbilities.h"

TArray<FFOLDInteractionOption> UInteractableActorComponent::GatherInteractionOptions_Implementation(
	const FFOLDInteractionQuery& Query) const
{
	if (!IsActive()) return {};
	auto Result = Options;
	auto* Target = Cast<AFOLDCharacter>(GetOwner());
	auto* System = Target && GetWorld() ? GetWorld()->GetSubsystem<UFOLDDialogueSubsystem>() : nullptr;
	if (System && System->CanTalk(Cast<AFOLDCharacter>(Query.Interactor.Get()), Target))
	{
		auto& Talk = Result.AddDefaulted_GetRef();
		Talk.Action = FOLDTags::Talk;
		Talk.Ability = UFOLDTalkInteraction::StaticClass();
		Talk.Label = NSLOCTEXT("FOLD", "Talk", "Поговорить");
		Talk.Priority = 100;
	}
	for (auto& Option : Result)
	{
		if (!Option.Cursor.IsValid()) Option.Cursor = InteractionContextTag;
	}
	return Result;
}
