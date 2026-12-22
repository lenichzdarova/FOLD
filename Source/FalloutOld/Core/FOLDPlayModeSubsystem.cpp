#include "Core/FOLDPlayModeSubsystem.h"

#include "Core/FOLDGameplayTags.h"

FGameplayTag UFOLDPlayModeSubsystem::GetModeTag() const
{
	return IsInCombat() ? FOLDTags::ModeCombat.GetTag() : FOLDTags::ModeExploration.GetTag();
}

bool UFOLDPlayModeSubsystem::ToggleCombatMode()
{
	return SetMode(IsInCombat() ? EFOLDPlayMode::Exploration : EFOLDPlayMode::Combat);
}

bool UFOLDPlayModeSubsystem::SetMode(EFOLDPlayMode NewMode)
{
	if (Phase != EPhase::Idle || NewMode == Mode) return false;
	if (NewMode != EFOLDPlayMode::Exploration && NewMode != EFOLDPlayMode::Combat) return false;

	const EFOLDPlayMode PreviousMode = Mode;
	TGuardValue<EPhase> Guard(Phase, EPhase::Applying);
	BeforeChange.Broadcast();
	Mode = NewMode;
	ApplyTag.Broadcast(GetModeTag());

	// Listeners can start commands in the new mode, but cannot interrupt this notification.
	Phase = EPhase::Notifying;
	OnModeChanged.Broadcast(PreviousMode, NewMode);
	return true;
}
