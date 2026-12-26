#include "Core/Experience/FOLDExperienceDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "Core/FOLDGameplayTags.h"
#include "Blueprint/UserWidget.h"
#include "UI/FOLDHUDLayout.h"
#include "UI/FOLDMenuScreen.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "PlayerController/PlayerControllerConfig.h"

bool FFOLDHUDWidget::Matches(EFOLDPlayMode Mode) const
{
	return Context == EFOLDHUDContext::Always
		|| (Context == EFOLDHUDContext::Exploration && Mode == EFOLDPlayMode::Exploration)
		|| (Context == EFOLDHUDContext::Combat && Mode == EFOLDPlayMode::Combat);
}

bool UFOLDExperienceDefinition::ValidateConfiguration(FString& OutError) const
{
	OutError.Reset();
	TSet<FName> Names;
	for (const FString& Plugin : GameFeaturesToEnable)
	{
		if (Plugin.IsEmpty() || Plugin.Len() >= NAME_SIZE || Plugin != Plugin.TrimStartAndEnd()
			|| Plugin.Contains(TEXT("/")) || Plugin.Contains(TEXT("\\")) || Plugin.Contains(TEXT(":"))
			|| FName(*Plugin).IsNone() || Names.Contains(FName(*Plugin)))
		{
			OutError = FString::Printf(TEXT("Invalid or duplicate Game Feature name '%s'"), *Plugin);
			return false;
		}
		Names.Add(FName(*Plugin));
	}
	for (int32 Index = 0; Index < RequiredAssets.Num(); ++Index)
	{
		if (!RequiredAssets[Index].ToSoftObjectPath().IsValid())
		{
			OutError = FString::Printf(TEXT("Missing required asset at index %d"), Index);
			return false;
		}
	}
	if (InitialMode != EFOLDPlayMode::Exploration && InitialMode != EFOLDPlayMode::Combat)
	{
		OutError = TEXT("Invalid initial play mode");
		return false;
	}
	if (bEnablePlayerControls && ControllerConfig && !ControllerConfig->IsUsable())
	{
		OutError = FString::Printf(TEXT("Incomplete controller configuration %s"), *ControllerConfig->GetPathName());
		return false;
	}
	if ((HUDLayout && HUDLayout->HasAnyClassFlags(CLASS_Abstract))
		|| (InitialMenu && InitialMenu->HasAnyClassFlags(CLASS_Abstract)))
	{
		OutError = TEXT("The HUD layout and initial menu must be concrete widget classes");
		return false;
	}
	for (int32 Index = 0; Index < HUDWidgets.Num(); ++Index)
	{
		const auto& Entry = HUDWidgets[Index];
		const bool bNativePoint = Entry.Point == FOLDTags::HUDParty || Entry.Point == FOLDTags::HUDStatus
			|| Entry.Point == FOLDTags::HUDActions || Entry.Point == FOLDTags::HUDNotices;
		if ((!HUDLayout && !bNativePoint) || !Entry.Point.MatchesTag(FOLDTags::HUDRoot) || Entry.Point == FOLDTags::HUDRoot
			|| !Entry.Widget || Entry.Widget->HasAnyClassFlags(CLASS_Abstract)
			|| (!Entry.Matches(EFOLDPlayMode::Exploration) && !Entry.Matches(EFOLDPlayMode::Combat)))
		{
			OutError = FString::Printf(TEXT("Invalid HUD widget or extension point at index %d"), Index);
			return false;
		}
	}
	for (int32 Index = 0; Index < CharacterAbilitySets.Num(); ++Index)
	{
		if (!IsValid(CharacterAbilitySets[Index].Get()))
		{
			OutError = FString::Printf(TEXT("Invalid character ability set at index %d"), Index);
			return false;
		}
		if (!CharacterAbilitySets[Index]->ValidateConfiguration(OutError)) return false;
	}
	return true;
}

#if WITH_EDITOR
EDataValidationResult UFOLDExperienceDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const auto ParentResult = Super::IsDataValid(Context);
	FString Error;
	if (!ValidateConfiguration(Error))
	{
		Context.AddError(FText::FromString(Error));
		return EDataValidationResult::Invalid;
	}
	return CombineDataValidationResults(ParentResult, EDataValidationResult::Valid);
}
#endif
