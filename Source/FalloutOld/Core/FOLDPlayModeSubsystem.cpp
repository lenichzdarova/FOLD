#include "Core/FOLDPlayModeSubsystem.h"

#include "AbilitySystemGlobals.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "PlayerController/FOLDSelectionComponent.h"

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
	if (NewMode == EFOLDPlayMode::Exploration) return ChangeMode(NewMode, nullptr);
	if (NewMode != EFOLDPlayMode::Combat) return false;

	// Manual combat has no roster. Align the controlled party member only.
	auto* PC = GetWorld()->GetFirstPlayerController();
	const auto* Selection = PC ? PC->FindComponentByClass<UFOLDSelectionComponent>() : nullptr;
	auto* Agent = Selection ? Cast<APawn>(Selection->GetSelected()) : nullptr;
	if (!Agent) Agent = Cast<APawn>(UFOLDStatics::GetPlayerCharacter(GetWorld()));
	if (!Agent) return ChangeMode(NewMode, nullptr);

	auto* Navigation = GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>();
	FFOLDCombatPlacement Placement;
	return Navigation && Navigation->PlanCombatEntry({Agent}, Placement)
		&& ChangeMode(NewMode, &Placement, Agent);
}

bool UFOLDPlayModeSubsystem::EnterCombat(const FFOLDCombatPlacement& Placement)
{
	return !Placement.IsEmpty() && ChangeMode(EFOLDPlayMode::Combat, &Placement);
}

bool UFOLDPlayModeSubsystem::ChangeMode(EFOLDPlayMode NewMode, const FFOLDCombatPlacement* Placement,
	TWeakObjectPtr<APawn> ManualHero)
{
	if (Phase != EPhase::Idle) return false;
	const EFOLDPlayMode PreviousMode = Mode;
	TGuardValue<EPhase> Guard(Phase, EPhase::Applying);
	if (PreviousMode != NewMode) BeforeChange.Broadcast();
	if (Placement)
	{
		auto* Navigation = GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>();
		if (!Navigation || !Navigation->ApplyCombatEntry(*Placement)) return false;
	}
	if (PreviousMode == NewMode) return true;

	Mode = NewMode;
	ApplyTag.Broadcast(GetModeTag());

	// Manual combat has one implicit turn. Encounters refill only in NextTurn.
	if (auto* Hero = ManualHero.Get())
	{
		if (auto* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Hero, true))
			UFOLDActionPointSet::Refill(*ASC);
	}

	// Listeners can start commands in the new mode, but cannot interrupt this notification.
	Phase = EPhase::Notifying;
	OnModeChanged.Broadcast(PreviousMode, NewMode);
	return true;
}
