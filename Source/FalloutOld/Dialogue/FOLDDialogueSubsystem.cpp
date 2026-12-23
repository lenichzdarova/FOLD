#include "Dialogue/FOLDDialogueSubsystem.h"

#include "Character/FOLDCharacterInstance.h"
#include "Combat/FOLDEncounter.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Dialogue/FOLDDialogueBridge.h"
#include "Dialogue/FOLDDialogueScreen.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "Core/FOLDGameplayTags.h"

bool UFOLDDialogueSubsystem::IsTalking(const UWorld* World)
{
	const auto* System = World ? World->GetSubsystem<UFOLDDialogueSubsystem>() : nullptr;
	return System && (System->Definition || System->bBusy);
}

const UFOLDDialogueFragment* UFOLDDialogueSubsystem::FindOfferSource(AFOLDCharacter* Player, AFOLDCharacter* Target) const
{
	if (Definition || bBusy || !IsValid(Player) || !IsValid(Target) || Player == Target
		|| Player->GetWorld() != GetWorld() || Target->GetWorld() != GetWorld()) return nullptr;
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	if (!Modes || Modes->IsInCombat() || Modes->IsApplyingMode()) return nullptr;
	const auto* Instance = Target->CharacterExtension->GetCharacterInstance();
	const auto* Type = Instance ? Instance->GetDefinition() : nullptr;
	return Type ? Cast<UFOLDDialogueFragment>(Type->FindFragment(UFOLDDialogueFragment::StaticClass())) : nullptr;
}

UFOLDDialogueDefinition* UFOLDDialogueSubsystem::Select(const UFOLDDialogueFragment& Fragment,
	const FFOLDRuleContext& Context) const
{
	for (const auto& Offer : Fragment.Offers)
	{
		if (IsValid(Offer.Dialogue) && Offer.Condition.Meets(Context)) return Offer.Dialogue;
	}
	return nullptr;
}

bool UFOLDDialogueSubsystem::CanTalk(AFOLDCharacter* Player, AFOLDCharacter* Target) const
{
	const auto* Fragment = FindOfferSource(Player, Target);
	FFOLDDialogueBridge Bridge;
	FFOLDRuleContext Context;
	return Fragment && Bridge.Read(Player, Target, Context) && Select(*Fragment, Context);
}

bool UFOLDDialogueSubsystem::Start(AFOLDCharacter* Player, AFOLDCharacter* Target)
{
	const auto* Fragment = FindOfferSource(Player, Target);
	auto* PC = GetWorld()->GetFirstPlayerController();
	auto* Layout = UPrimaryGameLayout::GetPrimaryGameLayout(PC);
	if (!Fragment || !Layout || UFOLDPrimaryGameLayout::BlocksGameplay(PC)) return false;
	TGuardValue<bool> Guard(bBusy, true);
	FFOLDDialogueBridge Bridge;
	FFOLDRuleContext Before;
	if (!Bridge.Read(Player, Target, Before)) return false;
	auto* Selected = Select(*Fragment, Before);
	TArray<FString> Errors, Warnings;
	if (!Selected || !Selected->Validate(Errors, Warnings)) return false;

	FFOLDRulePlan Plan;
	Plan.State = Before;
	if (!Session.Start(*Selected, Plan)) return false;
	Definition = Selected;
	Hero = Player;
	NPC = Target;
	for (auto* Member : { Player, Target })
	{
		Member->Health->OnDeathChanged.AddUniqueDynamic(this, &UFOLDDialogueSubsystem::OnDeath);
		Member->OnEndPlay.AddUniqueDynamic(this, &UFOLDDialogueSubsystem::OnParticipantEnd);
	}
	GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->BeforeModeChange().AddUObject(this, &UFOLDDialogueSubsystem::Close);
	Screen = Layout->PushWidgetToLayerStack<UFOLDDialogueScreen>(
		FOLDTags::LayerDialogue, UFOLDDialogueScreen::StaticClass());
	if (!Screen || !Screen->IsActivated() || !Definition || !Bridge.Commit(Before, Plan))
	{
		Close();
		return false;
	}
	if (!Definition) return false;
	Local = Plan.State.Local;
	if (Session.bFinished) Finish();
	else Show(Plan.State, false);
	return true;
}

void UFOLDDialogueSubsystem::Choose(FFOLDChoiceToken Token)
{
	if (!Definition || bBusy || Session.ID != Token.Session || Token.Step != Session.Step) return;
	TGuardValue<bool> Guard(bBusy, true);
	FFOLDDialogueBridge Bridge;
	FFOLDRuleContext Before;
	if (!Bridge.Read(Hero.Get(), NPC.Get(), Before))
	{
		Close();
		return;
	}
	Before.Local = Local;
	FFOLDRulePlan Plan;
	Plan.State = Before;
	auto Candidate = Session;
	if (!Candidate.Choose(*Definition, Token, Plan) || !Bridge.Commit(Before, Plan))
	{
		Show(Before, true);
		return;
	}
	if (!Definition) return;
	Session = MoveTemp(Candidate);
	Local = Plan.State.Local;
	if (Session.bFinished) Finish();
	else Show(Plan.State, false);
}

void UFOLDDialogueSubsystem::Show(const FFOLDRuleContext& Context, bool bFailed)
{
	if (!Screen || !Definition || !NPC.IsValid()) return;
	auto View = Session.Describe(*Definition, Context);
	auto* Portrait = Definition->Portrait.Get();
	const auto* Instance = NPC->CharacterExtension->GetCharacterInstance();
	const auto* Type = Instance ? Cast<UFOLDCharacterDefinition>(Instance->GetDefinition()) : nullptr;
	if (Type)
	{
		if (!Portrait) Portrait = Type->Portrait.LoadSynchronous();
		if (View.Speaker.IsEmpty()) View.Speaker = Type->Name;
	}
	if (bFailed) View.Notice = NSLOCTEXT("FOLD", "DialogueRetry", "Условия изменились. Выберите другой ответ.");
	if (Screen) Screen->Present(View, Portrait);
}

void UFOLDDialogueSubsystem::Finish()
{
	const auto Outcome = Session.Exit;
	auto* Player = Hero.Get();
	auto* Target = NPC.Get();
	Close();
	if (!IsValid(Player) || !IsValid(Target)) return;
	if (Outcome == EFOLDDialogueExit::Combat)
	{
		if (auto* Fight = GetWorld()->GetSubsystem<UFOLDEncounter>()) Fight->Start({ Player }, { Target });
	}
	else if (Outcome == EFOLDDialogueExit::Trade) OnTradeRequested.Broadcast(Player, Target);
}

void UFOLDDialogueSubsystem::OnDeath(bool bDead)
{
	if (bDead) Close();
}

void UFOLDDialogueSubsystem::OnParticipantEnd(AActor* Actor, EEndPlayReason::Type Reason)
{
	Close();
}

void UFOLDDialogueSubsystem::OnScreenDeactivated(const UFOLDDialogueScreen* Deactivated)
{
	if (Screen == Deactivated) Close();
}

void UFOLDDialogueSubsystem::Close()
{
	for (auto* Member : { Hero.Get(), NPC.Get() })
	{
		if (!Member) continue;
		Member->Health->OnDeathChanged.RemoveDynamic(this, &UFOLDDialogueSubsystem::OnDeath);
		Member->OnEndPlay.RemoveDynamic(this, &UFOLDDialogueSubsystem::OnParticipantEnd);
	}
	if (auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()) Modes->BeforeModeChange().RemoveAll(this);
	auto* Previous = Screen.Get();
	Screen = nullptr;
	Definition = nullptr;
	Hero.Reset();
	NPC.Reset();
	Local.Reset();
	Session = {};
	if (IsValid(Previous) && Previous->IsActivated()) Previous->DeactivateWidget();
}

void UFOLDDialogueSubsystem::Deinitialize()
{
	Close();
	Super::Deinitialize();
}
