#include "Dialogue/FOLDDialogueSubsystem.h"

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Combat/FOLDEncounterRoster.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Contracts/FOLDInteractionView.h"
#include "Dialogue/FOLDDialogueBridge.h"
#include "Dialogue/FOLDDialogueScreen.h"
#include "UI/FOLDRetroTheme.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "Core/FOLDGameplayTags.h"
#include "World/FOLDCommunity.h"

bool UFOLDDialogueSubsystem::IsTalking(const UWorld* World)
{
	const auto* System = World ? World->GetSubsystem<UFOLDDialogueSubsystem>() : nullptr;
	return System && (System->Definition || System->bBusy);
}

const UFOLDDialogueFragment* UFOLDDialogueSubsystem::FindOfferSource(AFOLDCharacter* Player, AFOLDCharacter* Target) const
{
	if (Definition || bBusy || !IsValid(Player) || !IsValid(Target) || Player == Target
		|| !UFOLDCharacterFeaturesFragment::HasFeature(*Player, UFOLDDialogueParticipantComponent::StaticClass())
		|| !UFOLDCharacterFeaturesFragment::HasFeature(*Target, UFOLDDialogueParticipantComponent::StaticClass())
		|| Player->Health->bDead || Target->Health->bDead
		|| Player->GetWorld() != GetWorld() || Target->GetWorld() != GetWorld()) return nullptr;
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	if (!Modes || Modes->IsInCombat() || Modes->IsChangingMode()) return nullptr;
	const auto* Instance = Target->CharacterExtension->GetCharacterInstance();
	const auto* Type = Instance ? Instance->GetDefinition() : nullptr;
	return Type ? Cast<UFOLDDialogueFragment>(Type->FindFragment(UFOLDDialogueFragment::StaticClass())) : nullptr;
}

UFOLDDialogueDefinition* UFOLDDialogueSubsystem::Select(const UFOLDDialogueFragment& Fragment,
	const FFOLDRuleContext& Context) const
{
	for (const auto& Offer : Fragment.Offers)
	{
		if (!IsValid(Offer.Dialogue) || !Offer.Condition.Meets(Context)) continue;
#if WITH_EDITORONLY_DATA
		if (GetWorld()->WorldType == EWorldType::PIE)
			if (auto* Preview = PreviewOverrides.Find(Offer.Dialogue)) return Preview->Get();
#endif
		return Offer.Dialogue;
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
	if (!Bridge.ReadHistory(Selected->GetPrimaryAssetId(), Before)) return false;

	FFOLDRulePlan Plan;
	Plan.State = Before;
	FFOLDDialogueSession Candidate;
	if (!Candidate.Start(*Selected, Plan)) return false;
	Definition = Selected;
	Hero = Player;
	NPC = Target;
	for (auto* Member : { Player, Target })
	{
		Member->Health->OnDeathChanged.AddUniqueDynamic(this, &UFOLDDialogueSubsystem::OnDeath);
		Member->OnEndPlay.AddUniqueDynamic(this, &UFOLDDialogueSubsystem::OnParticipantEnd);
	}
	GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->BeforeModeChange().AddUObject(this, &UFOLDDialogueSubsystem::Close);
	if (!Candidate.bFinished)
	{
		Screen = Layout->PushWidgetToLayerStack<UFOLDDialogueScreen>(
			FOLDTags::LayerDialogue, UFOLDDialogueScreen::StaticClass());
		if (!Screen || !Screen->IsActivated() || !Definition)
		{
			Close();
			return false;
		}
	}
	if (ApplyTransition(MoveTemp(Candidate), Bridge, Before, Plan)) return true;
	Close();
	return false;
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
	if (!Definition || !Bridge.ReadHistory(Definition->GetPrimaryAssetId(), Before))
	{
		Close();
		return;
	}
	Before.Local = Local;
	FFOLDRulePlan Plan;
	Plan.State = Before;
	auto Candidate = Session;
	if (!Candidate.Choose(*Definition, Token, Plan))
	{
		Show(Before, NSLOCTEXT("FOLD", "DialogueRetry", "Условия изменились. Выберите другой ответ."));
		return;
	}
	ApplyTransition(MoveTemp(Candidate), Bridge, Before, Plan);
}

bool UFOLDDialogueSubsystem::ApplyTransition(FFOLDDialogueSession&& Candidate, FFOLDDialogueBridge& Bridge,
	const FFOLDRuleContext& Before, const FFOLDRulePlan& Plan)
{
	if (!Definition || !Hero.IsValid() || !NPC.IsValid())
	{
		Close();
		return false;
	}
	if (Candidate.bFinished && Candidate.Exit == EFOLDDialogueExit::Combat)
		return StartCombat(Definition->Nodes.FindChecked(Candidate.Current), Bridge, Before, Plan);

	if (!Bridge.Commit(Before, Plan))
	{
		Show(Before, NSLOCTEXT("FOLD", "DialogueCommitFailed", "Не удалось выполнить действие. Выберите другой ответ."));
		return false;
	}
	if (!Definition) return false;
	if (Candidate.bFinished)
	{
		auto* Player = Hero.Get();
		auto* Target = NPC.Get();
		Close();
		if (Candidate.Exit == EFOLDDialogueExit::Trade && IsValid(Player) && IsValid(Target))
		{
			const auto* Society = GetWorld()->GetSubsystem<UFOLDCommunity>();
			if (Society && Society->CanTrade(*Player, *Target))
			{
				OnTradeRequested.Broadcast(Player, Target);
				// Let a scenario handle the request first. Use the same controller contract as the world action.
				if (!IsValid(Player) || !IsValid(Target)) return true;
				auto* View = IFOLDInteractionView::Find(GetWorld());
				if (View && !View->IsInteractionBlocked()) View->RequestExchange(*Player, *Target, true);
			}
		}
		return true;
	}
	Session = MoveTemp(Candidate);
	Local = Plan.State.Local;
	Show(Plan.State);
	return true;
}

void UFOLDDialogueSubsystem::Show(const FFOLDRuleContext& Context, const FText& Notice)
{
	if (!Screen || !Definition || !NPC.IsValid()) return;
	auto View = Session.Describe(*Definition, Context);
	auto* Portrait = Definition->Portrait.Get();
	const auto* Instance = NPC->CharacterExtension->GetCharacterInstance();
	const auto* Type = Instance ? Cast<UFOLDCharacterDefinition>(Instance->GetDefinition()) : nullptr;
	if (Type)
	{
		if (!Instance->Appearance().Portrait.IsNone())
		{
			if (auto* Theme = UFOLDRetroTheme::Get()) Portrait = Theme->Texture(Theme->Portrait(Instance));
		}
		if (!Portrait) Portrait = Type->Portrait.LoadSynchronous();
		if (!Portrait)
		{
			if (auto* Theme = UFOLDRetroTheme::Get()) Portrait = Theme->Texture(Theme->Art(Type,NAME_None));
		}
		if (View.Speaker.IsEmpty() || View.Speaker.EqualTo(Type->Name)) View.Speaker = Instance->DisplayName();
	}
	if (!Notice.IsEmpty() && View.HasEnabledResponse()) View.Notice = Notice;
	if (Screen) Screen->Present(View, Portrait);
}

bool UFOLDDialogueSubsystem::StartCombat(const FFOLDDialogueNode& ExitNode, FFOLDDialogueBridge& Bridge,
	const FFOLDRuleContext& Before, const FFOLDRulePlan& Plan)
{
	const auto Player = Hero;
	const auto* Roster = ExitNode.Roster ? ExitNode.Roster.Get() : &UFOLDEncounterRoster::ForWorld(GetWorld());
	TArray<AFOLDCharacter*> Allies, Opponents;
	if (!IsValid(Roster) || !Roster->ResolveTeams(Player.Get(), NPC.Get(), Allies, Opponents))
	{
		const auto Reason = NSLOCTEXT("FOLD", "DialogueRosterUnavailable", "Не удалось собрать участников боя.");
		if (Screen) Show(Before, Reason);
		else if (Player.IsValid() && Player->Hero) Player->Hero->OnNotice.Broadcast(Reason);
		return false;
	}
	if (!Definition || !Player.IsValid() || !NPC.IsValid()) return false;

	auto* Fight = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	bool bCommitted = false;
	auto Prepare = [&]()
	{
		if (!Definition || !Hero.IsValid() || !NPC.IsValid()) return false;
		bCommitted = Bridge.Commit(Before, Plan);
		return bCommitted && Definition && Hero.IsValid() && NPC.IsValid();
	};
	auto Result = Fight ? Fight->TryStart(Allies, Opponents, Prepare) : EFOLDEncounterStart::Busy;
	// Commit can close the dialogue via party callbacks. Its effects are already final.
	if (bCommitted && Result == EFOLDEncounterStart::Rejected) Result = EFOLDEncounterStart::Interrupted;
	if (Result == EFOLDEncounterStart::Started)
	{
		// BeforeModeChange normally removed the screen already.
		if (Definition) Close();
		return true;
	}

	FText Reason;
	switch (Result)
	{
	case EFOLDEncounterStart::InvalidAllies:
		Reason = NSLOCTEXT("FOLD", "DialogueNoAlly", "Персонаж не готов к бою.");
		break;
	case EFOLDEncounterStart::InvalidOpponents:
		Reason = NSLOCTEXT("FOLD", "DialogueNoOpponent", "Противник недоступен.");
		break;
	case EFOLDEncounterStart::NoPlacement:
		Reason = NSLOCTEXT("FOLD", "DialogueNoPlacement", "Нет свободного места для начала боя.");
		break;
	case EFOLDEncounterStart::Rejected:
		Reason = NSLOCTEXT("FOLD", "DialogueFightRejected", "Не удалось выполнить условия для начала боя.");
		break;
	case EFOLDEncounterStart::Interrupted:
		Reason = NSLOCTEXT("FOLD", "DialogueFightInterrupted", "Начало боя прервано.");
		break;
	default:
		Reason = NSLOCTEXT("FOLD", "DialogueCombatBusy", "Сейчас нельзя начать бой.");
		break;
	}

	// Only a refusal before publication can be retried with the old token.
	const bool bRetry = Result == EFOLDEncounterStart::Rejected || Result == EFOLDEncounterStart::Busy
		|| Result == EFOLDEncounterStart::NoPlacement;
	if (Definition && Screen && bRetry)
		Show(Before, Reason);
	else
	{
		Close();
		if (Player.IsValid() && Player->Hero) Player->Hero->OnNotice.Broadcast(Reason);
	}
	return false;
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

AFOLDCharacter* UFOLDDialogueSubsystem::Speaker() const
{
	return Screen ? NPC.Get() : nullptr;
}

bool UFOLDDialogueSubsystem::IsPair(const AFOLDCharacter* Player, const AFOLDCharacter* Provider) const
{
	return Screen && Player && Provider && NPC.Get() == Provider && Hero.Get() == Player && !bBusy;
}
