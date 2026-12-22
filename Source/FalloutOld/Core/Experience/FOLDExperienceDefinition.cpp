#include "Core/Experience/FOLDExperienceDefinition.h"

#include "GameplayAbilities/FOLDAbilitySet.h"
#include "PlayerController/PlayerControllerConfig.h"

bool UFOLDExperienceDefinition::ValidateConfiguration(FString& OutError) const
{
	OutError.Reset();
	if (InitialMode != EFOLDPlayMode::Exploration && InitialMode != EFOLDPlayMode::Combat)
	{
		OutError = TEXT("Invalid initial play mode");
		return false;
	}
	if (bEnablePlayerControls && ControllerConfig &&
		(!ControllerConfig->InputHandlerClass || !ControllerConfig->CursorContextClass || !ControllerConfig->InputConfig))
	{
		OutError = FString::Printf(TEXT("Incomplete controller configuration %s"), *ControllerConfig->GetPathName());
		return false;
	}
	for (int32 Index = 0; Index < CharacterAbilitySets.Num(); ++Index)
	{
		if (!IsValid(CharacterAbilitySets[Index].Get()))
		{
			OutError = FString::Printf(TEXT("Invalid character ability set at index %d"), Index);
			return false;
		}
	}
	return true;
}
