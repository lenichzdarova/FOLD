#include "Mechanics/Interaction/InteractableActorComponent.h"

TArray<FFOLDInteractionOption> UInteractableActorComponent::GatherInteractionOptions_Implementation(
	const FFOLDInteractionQuery& Query) const
{
	if (!IsActive()) return {};
	auto Result = Options;
	for (auto& Option : Result)
	{
		if (!Option.Cursor.IsValid()) Option.Cursor = InteractionContextTag;
	}
	return Result;
}
