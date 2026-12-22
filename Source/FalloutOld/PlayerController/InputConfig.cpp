#include "PlayerController/InputConfig.h"

#include "Core/FOLDGameplayTags.h"
#include "EnhancedActionKeyMapping.h"

const UInputAction* UInputConfig::FindToggleCombatAction() const
{
	// An explicit entry (including None to disable the binding) always takes priority.
	if (const auto* Configured = InputActions.Find(FOLDTags::InputToggleCombat))
	{
		return Configured->Get();
	}

	// DA_DefaultInputConfig predates the tag. Reuse its existing mapping without
	// loading another asset, adding a key, or modifying a shared mapping context.
	if (InputMappingContext)
	{
		static const FName LegacyName(TEXT("IA_Battle"));
		for (const auto& Mapping : InputMappingContext->GetMappings())
		{
			if (Mapping.Action && Mapping.Action->GetFName() == LegacyName) return Mapping.Action.Get();
		}
	}
	return nullptr;
}
