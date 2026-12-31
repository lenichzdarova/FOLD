#include "PlayerController/FOLDSelectionComponent.h"

#include "Character/FOLDHeroComponent.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Core/Misc/FOLDStatics.h"
#include "Engine/World.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "PlayerController/FOLDPlayerView.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "GameplayActors/FOLDCharacter.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "GameFramework/PlayerController.h"

AActor* UFOLDSelectionComponent::GetSelected() const
{
	return Selected.IsValid() ? Selected->GetOwner() : nullptr;
}

bool UFOLDSelectionComponent::CanChangeOrder() const
{
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	auto* PC = Cast<APlayerController>(GetOwner());
	return PC && Modes && !Modes->IsInCombat() && !Modes->IsChangingMode()
		&& !UFOLDPrimaryGameLayout::BlocksGameplay(PC);
}

bool UFOLDSelectionComponent::FocusMember(FGuid ID)
{
	auto* Actor = UFOLDStatics::PartyActor(this,ID);
	if (!Actor || !SelectMember(Actor)) return false;
	auto* PC = Cast<APlayerController>(GetOwner());
	auto* View = PC ? Cast<AFOLDPlayerView>(PC->GetViewTarget()) : nullptr;
	return View && View->SetActorLocation(Actor->GetActorLocation());
}

bool UFOLDSelectionComponent::SelectMember(AActor* Actor)
{
	return Choose(Actor,false);
}

bool UFOLDSelectionComponent::SelectFromPartyScreen(AActor* Actor)
{
	return Choose(Actor,true);
}

bool UFOLDSelectionComponent::Choose(AActor* Actor, bool bPartyScreen)
{
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	if (!CanChangeOrder() && !(bPartyScreen && Modes && !Modes->IsInCombat() && !Modes->IsChangingMode()))
	{
		if (auto* Presenter = GetOwner()->FindComponentByClass<UFOLDInteractionPresenter>())
			Presenter->ShowNotice(NSLOCTEXT("FOLD","PartyBusy","Смена персонажа недоступна во время боя или открытого действия."));
		return false;
	}
	auto* Party = UFOLDStatics::GetPlayerParty(this);
	auto* Target = Cast<AFOLDCharacter>(Actor);
	const auto* Encounter = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	if (!Party || !IsValid(Target) || Target->GetWorld() != GetWorld() || !Target->GetEntityInstance()
		|| !UFOLDStatics::CanLead(Target) || !Cast<APlayerController>(GetOwner())) return false;
	const auto ID = Target->GetEntityInstance()->GetInstanceID();
	if (Encounter && Encounter->HasEncounter()) return Encounter->GetActive() == Target && Target == GetSelected();
	if (UFOLDStatics::PartyActor(this, ID) != Target || !Party->Select(ID)) return false;
	return Assign(Target) && GetSelected() == Target;
}

bool UFOLDSelectionComponent::Assign(AFOLDCharacter* Actor)
{
	auto* PC = Cast<APlayerController>(GetOwner());
	auto* Hero = IsValid(Actor) ? Actor->Hero.Get() : nullptr;
	if (!PC || Hero == Selected.Get()) return PC && Hero;
	const auto* Party = UFOLDStatics::GetPlayerParty(this);
	const auto* Old = Cast<AFOLDCharacter>(GetSelected());
	const auto* Previous = Old && Party && Old->GetEntityInstance()
		? Party->GetOrder().Find(Old->GetEntityInstance()->GetInstanceID()) : nullptr;
	const auto* Combat = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	const bool bKeepMove = Previous && Hero && Combat && !Combat->HasEncounter()
		&& Previous->Leader == Old->GetEntityInstance()->GetInstanceID()
		&& !Previous->Members.Contains(Actor->GetEntityInstance()->GetInstanceID());
	if (auto* Presenter = PC->FindComponentByClass<UFOLDInteractionPresenter>()) Presenter->StopAiming();
	ClearSelection(bKeepMove);
	if (IsValid(Hero))
	{
		Selected = Hero;
		Hero->Assign(PC);
		if (auto* Presenter = PC->FindComponentByClass<UFOLDInteractionPresenter>())
		{
			Presenter->ClosePopup();
			NoticeHandle = Hero->OnNotice.AddUObject(Presenter, &UFOLDInteractionPresenter::ShowNotice);
		}
	}
	OnSelectionChanged.Broadcast();
	return Selected.IsValid();
}

UFOLDHeroComponent* UFOLDSelectionComponent::ResolveHero()
{
	auto* Party = UFOLDStatics::GetPlayerParty(this);
	auto* Encounter = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	const bool bCombat = Encounter && Encounter->HasEncounter();
	auto* Actor = bCombat ? Encounter->GetActive() : Party ? UFOLDStatics::PartyActor(this, Party->GetOrder().Active) : nullptr;
	if (!Party || !UFOLDStatics::CanLead(Actor) || !Actor->GetEntityInstance()
		|| !Party->ContainsMember(Actor->GetEntityInstance()->GetInstanceID())) Actor = nullptr;
	if (Actor != GetSelected()) Assign(Actor);
	return Selected.Get();
}

void UFOLDSelectionComponent::ClearSelection(bool bKeepMove)
{
	auto* Hero = Selected.Get();
	Selected.Reset();
	if (Hero)
	{
		Hero->OnNotice.Remove(NoticeHandle);
		Hero->Assign(nullptr, bKeepMove);
	}
}

void UFOLDSelectionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearSelection();
	Super::EndPlay(Reason);
}
