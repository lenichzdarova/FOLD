#include "Combat/FOLDCombatSubsystem.h"
#include "Core/FOLDPlayModeSubsystem.h"

#include "AI/FOLDTactics.h"
#include "Combat/FOLDCombatRules.h"
#include "Combat/FOLDCombatPlan.h"
#include "Combat/FOLDEncounterRoster.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/World.h"
#include "Rules/FOLDRuleScope.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "TimerManager.h"

namespace
{
	bool IsCombatant(const AFOLDCharacter* Character)
	{
		return IsValid(Character) && !Character->IsActorBeingDestroyed() && !Character->Health->bDead
			&& Character->Actions->HasReachedInitState(FOLDTags::GameplayReady);
	}
}

bool UFOLDCombatSubsystem::Start(const TArray<AFOLDCharacter*>& Allies, const TArray<AFOLDCharacter*>& Opponents)
{
	return TryStart(Allies, Opponents, []() { return true; }) == EFOLDEncounterStart::Started;
}

bool UFOLDCombatSubsystem::StartHostilities(AFOLDCharacter* Player, AFOLDCharacter* Opponent, AFOLDCharacter* Initiator)
{
	if (!IsValid(Player) || !IsValid(Opponent) || Player == Opponent
		|| (Initiator != Player && Initiator != Opponent)
		|| Player->GetWorld() != GetWorld() || Opponent->GetWorld() != GetWorld()) return false;
	TArray<AFOLDCharacter*> Allies, Opponents;
	if (!UFOLDEncounterRoster::ForWorld(GetWorld()).ResolveTeams(Player, Opponent, Allies, Opponents)) return false;
	return TryStart(Allies, Opponents, [] { return true; }, Initiator) == EFOLDEncounterStart::Started;
}

EFOLDEncounterStart UFOLDCombatSubsystem::TryStart(const TArray<AFOLDCharacter*>& Allies,
	const TArray<AFOLDCharacter*>& Opponents, TFunctionRef<bool()> Prepare, AFOLDCharacter* Initiator)
{
	auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	if (bChanging || bAttacking || HasEncounter() || !Modes || Modes->IsChangingMode())
		return EFOLDEncounterStart::Busy;
	TGuardValue<bool> Guard(bChanging, true);
	TArray<FParticipant> Participants;
	TSet<AFOLDCharacter*> Seen;
	auto AddTeam = [&](const TArray<AFOLDCharacter*>& Team, bool bNPC)
	{
		for (auto* Member : Team)
		{
			if (!IsCombatant(Member) || Member->GetWorld() != GetWorld() || Seen.Contains(Member)) return false;
			const auto* Instance = Member->CharacterExtension->GetCharacterInstance();
			if (!Instance) return false;
			Seen.Add(Member);
			Participants.Add(FParticipant{ Member, bNPC });
		}
		return true;
	};
	if (Allies.IsEmpty() || !AddTeam(Allies, false)) return EFOLDEncounterStart::InvalidAllies;
	if (Opponents.IsEmpty() || !AddTeam(Opponents, true)) return EFOLDEncounterStart::InvalidOpponents;
	const int32 First = Initiator ? Participants.IndexOfByPredicate([Initiator](const FParticipant& Entry)
	{
		return Entry.Character.Get() == Initiator;
	}) : 0;
	if (First == INDEX_NONE) return EFOLDEncounterStart::InvalidAllies;

	// Preflight before committing dialogue effects or cancelling exploration commands.
	auto* Navigation = GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>();
	TArray<APawn*> Agents;
	for (const auto& Entry : Participants) Agents.Add(Entry.Character.Get());
	FFOLDCombatPlacement Placement;
	if (!Navigation || !Navigation->PlanCombatEntry(Agents, Placement)) return EFOLDEncounterStart::NoPlacement;

	// Party, mode and command delegates can remove an actor synchronously.
	auto Ready = [&Participants]()
	{
		return !Participants.ContainsByPredicate([](const FParticipant& Entry)
		{
			return !IsCombatant(Entry.Character.Get());
		});
	};
	if (!Prepare()) return EFOLDEncounterStart::Rejected;
	if (!Ready()) return EFOLDEncounterStart::Interrupted;

	const bool bEnterCombat = !Modes->IsInCombat();
	// A real mode change already stops commands through BeforeModeChange.
	if (!bEnterCombat)
	{
		for (const auto& Entry : Participants)
		{
			if (auto* Member = Entry.Character.Get()) Member->Actions->CancelActive();
		}
		if (!Modes->IsInCombat() || !Ready()) return EFOLDEncounterStart::Interrupted;
	}
	if (!Modes->EnterCombat(Placement) || !Modes->IsInCombat() || !Ready())
	{
		if (bEnterCombat && Modes->IsInCombat()) Modes->SetMode(EFOLDPlayMode::Exploration);
		return EFOLDEncounterStart::Interrupted;
	}

	Encounter = NewObject<UFOLDEncounter>(this);
	Encounter->Order = MoveTemp(Participants);
	Encounter->Initiator = First;
	Journal = NewObject<UFOLDCombatLog>(this);
	Modes->OnModeChanged.AddUniqueDynamic(this, &UFOLDCombatSubsystem::OnModeChanged);
	Tactics = NewObject<UFOLDTactics>(this);
	GetWorld()->GetTimerManager().SetTimer(Timer, this, &UFOLDCombatSubsystem::UpdateTurn, FMath::Max(0.05f, GetDefault<UFOLDCombatRules>()->DecisionInterval), true);
	NextTurn();
	return HasEncounter() ? EFOLDEncounterStart::Started : EFOLDEncounterStart::Interrupted;
}

AFOLDCharacter* UFOLDCombatSubsystem::GetActive() const
{
	return Encounter ? Encounter->Active() : nullptr;
}

const UFOLDCombatSubsystem::FParticipant* UFOLDCombatSubsystem::Find(const AActor* Actor) const
{
	return Encounter ? Encounter->Find(Actor) : nullptr;
}

bool UFOLDCombatSubsystem::Join(AFOLDCharacter* Character, bool bOpponent)
{
	if (!Encounter || bChanging || bAttacking || !IsCombatant(Character)
		|| Character->GetWorld() != GetWorld() || Find(Character)) return false;
	TGuardValue<bool> Guard(bChanging, true);
	auto* Nav = GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>();
	FFOLDCombatPlacement Placement;
	if (!Nav || !Nav->PlanCombatEntry({Character}, Placement)) return false;
	Character->Actions->CancelActive();
	if (!Encounter || !IsCombatant(Character) || !Nav->ApplyCombatEntry(Placement)
		|| !Encounter || !IsCombatant(Character)) return false;
	Encounter->Order.Add({Character, bOpponent});
	Journal->Record({EFOLDCombatEvent::Join, GetRound(), Character->CharacterName(), {}});
	return true;
}

bool UFOLDCombatSubsystem::IsHostile(const AActor* First, const AActor* Second) const
{
	const auto* A = Find(First);
	const auto* B = Find(Second);
	return A && B && A->bNPC != B->bNPC;
}

TArray<AFOLDCharacter*> UFOLDCombatSubsystem::EnemiesOf(const AFOLDCharacter* Source) const
{
	TArray<AFOLDCharacter*> Result;
	if (!Encounter) return Result;
	for (const auto& Entry : Encounter->Order)
	{
		auto* Member = Entry.Character.Get();
		if (IsCombatant(Member) && IsHostile(Source, Member)) Result.Add(Member);
	}
	return Result;
}

bool UFOLDCombatSubsystem::BothSidesAlive() const
{
	bool bAlly = false;
	bool bOpponent = false;
	for (const auto& Entry : Encounter->Order)
	{
		if (!IsCombatant(Entry.Character.Get())) continue;
		if (Entry.bNPC) bOpponent = true;
		else bAlly = true;
	}
	return bAlly && bOpponent;
}

bool UFOLDCombatSubsystem::CanAct(const AActor* Actor) const
{
	return IsValid(Actor) && !bChanging && !bAttacking && (!Encounter || (GetActive() == Actor
		&& IsCombatant(GetActive()) && GetActive()->Combat->IsTakingTurn()
		&& !GetActive()->Combat->Severity(EFOLDConditionType::Unconscious)));
}

void UFOLDCombatSubsystem::NextTurn()
{
	TGuardValue<bool> Guard(bChanging, true);
	if (auto* Previous = GetActive())
	{
		Previous->Combat->EndTurn();
		Previous->Combat->bTakingTurn = false;
		Previous->Actions->CancelActive();
	}
	if (!Encounter) return;
	if (!BothSidesAlive())
	{
		GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->SetMode(EFOLDPlayMode::Exploration);
		return;
	}
	do { Encounter->Advance(); } while (!IsCombatant(GetActive()));
	Decisions = 0;
	LastBudget = INDEX_NONE;
	TurnStarted = GetWorld()->GetTimeSeconds();
	auto* Active = GetActive();
	if (!Active->Combat->BeginTurn() || GetActive() != Active || !IsCombatant(Active))
	{
		if (GetActive() == Active) Journal->Record({EFOLDCombatEvent::Skip, GetRound(), Active->CharacterName(), {}});
		return;
	}
	Active->Combat->bTakingTurn = true;
	UFOLDActionPointSet::Refill(*Active->GetAbilitySystemComponent());
	if (GetActive() == Active) Journal->Record({EFOLDCombatEvent::Turn, GetRound(), Active->CharacterName(), {}});
	if (GetActive() == Active) OnTurnChanged.Broadcast(Active);
}

bool UFOLDCombatSubsystem::EndTurn(AFOLDCharacter* Character)
{
	if (!Character || GetActive() != Character || !CanAct(Character)) return false;
	NextTurn();
	return true;
}

void UFOLDCombatSubsystem::UpdateTurn()
{
	if (bChanging || bAttacking || !Encounter) return;
	auto* Active = GetActive();
	if (!IsCombatant(Active) || !Active->Combat->IsTakingTurn()
		|| Active->Combat->Severity(EFOLDConditionType::Unconscious) || !BothSidesAlive())
	{
		NextTurn();
		return;
	}
	if (!Find(Active)->bNPC) return;
	const auto* Rules = GetDefault<UFOLDCombatRules>();
	if (Active->Actions->GetActiveID().IsValid())
	{
		if (GetWorld()->GetTimeSeconds() - TurnStarted >= Rules->ActionTimeout) NextTurn();
		return;
	}
	const int32 Budget = FFOLDCostPlan::AvailableActionPoints(*Active->GetAbilitySystemComponent());
	if (Budget <= 0 || Budget == LastBudget || Decisions >= Rules->MaxDecisions)
	{
		NextTurn();
		return;
	}
	TArray<AFOLDCharacter*> Allies;
	TArray<AFOLDCharacter*> Enemies;
	for (const auto& Entry : Encounter->Order)
	{
		if (IsCombatant(Entry.Character.Get())) (Entry.bNPC ? Allies : Enemies).Add(Entry.Character.Get());
	}
	LastBudget = Budget;
	++Decisions;
	TurnStarted = GetWorld()->GetTimeSeconds();
	if (!Tactics->Act(*Active, Enemies, Allies) && Active == GetActive()) NextTurn();
}

FFOLDCombatPreview UFOLDCombatSubsystem::Preview(AFOLDCharacter* Source, AFOLDCharacter* Target,
	const FFOLDCombatChoice& Choice) const
{
	FFOLDCombatPreview View;
	if (!IsCombatant(Source) || Source->GetWorld() != GetWorld() || !CanAct(Source)) return View;
	auto* ASC = Cast<UFOLDAbilitySystemComponent>(Source->GetAbilitySystemComponent());
	const auto* Spec = ASC ? ASC->FindCombatSpec(Choice) : nullptr;
	if (!Spec || !Spec->Ability || !Spec->Ability->CanActivateAbility(Spec->Handle, ASC->AbilityActorInfo.Get())) return View;
	auto Scope = FFOLDRuleScope::ForActors(Source, Target);
	if (!Source->Actions->MeetsRule(FOLDTags::Attack, Scope)) return View;
	FFOLDCombatPlan Plan;
	View.Result = Plan.Build(*this, *Source, Target, Choice);
	if (View.Result != EFOLDActionResult::Success) return View;
	View.Cost = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat() ? Plan.Cost : 0;
	View.Chance = Plan.Chance;
	View.DamageOnHit = Plan.ExpectedDamage;
	if (!FFOLDCostPlan(View.Cost).CanAfford(*ASC)) View.Result = EFOLDActionResult::NotEnoughActionPoints;
	return View;
}

EFOLDActionResult UFOLDCombatSubsystem::Execute(AFOLDCharacter* Source, AFOLDCharacter* Target,
	const FFOLDCombatChoice& Choice)
{
	if (!IsCombatant(Source) || !CanAct(Source)) return EFOLDActionResult::NotReady;
	auto* ASC = Cast<UFOLDAbilitySystemComponent>(Source->GetAbilitySystemComponent());
	const auto* Spec = ASC ? ASC->FindCombatSpec(Choice) : nullptr;
	if (!Spec) return EFOLDActionResult::NotReady;
	const auto Handle = Spec->Handle;
	TGuardValue<bool> Guard(bAttacking, true);
	auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	const bool bInCombat = Modes->IsInCombat();
	FFOLDCombatPlan Plan;
	const auto Result = Plan.Build(*this, *Source, Target, Choice);
	if (Result != EFOLDActionResult::Success) return Result;
	const auto* Initial = Encounter.Get();
	auto Apply = [&]()
	{
		// GAS attribute listeners can synchronously switch maps, equipment or turns.
		if (!IsCombatant(Source) || Modes->IsInCombat() != bInCombat || Encounter.Get() != Initial
			|| (Encounter && GetActive() != Source)) return false;
		const auto* Current = IsValid(ASC) ? ASC->FindCombatSpec(Choice) : nullptr;
		if (!Current || Current->Handle != Handle) return false;
		FFOLDCombatPlan Checked;
		if (Checked.Build(*this, *Source, Target, Choice) != EFOLDActionResult::Success
			|| Checked.Cost != Plan.Cost || Checked.Weapon != Plan.Weapon || Checked.Command.Action != Plan.Command.Action) return false;
		return Checked.Apply(*Source, Target, Encounter ? Journal.Get() : nullptr, GetRound());
	};
	const bool bApplied = bInCombat
		? FFOLDCostPlan::TrySpendForAction(*ASC, Plan.Cost, Apply) : Apply();
	return bApplied ? EFOLDActionResult::Success : EFOLDActionResult::Failed;
}

void UFOLDCombatSubsystem::OnModeChanged(EFOLDPlayMode PreviousMode, EFOLDPlayMode NewMode)
{
	if (NewMode == EFOLDPlayMode::Exploration)
	{
		Stop();
		OnTurnChanged.Broadcast(nullptr);
	}
}

void UFOLDCombatSubsystem::Stop()
{
	GetWorld()->GetTimerManager().ClearTimer(Timer);
	if (auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>())
		Modes->OnModeChanged.RemoveDynamic(this, &UFOLDCombatSubsystem::OnModeChanged);
	if (auto* Active = GetActive()) Active->Combat->bTakingTurn = false;
	const int32 Round = GetRound();
	Encounter = nullptr;
	if (Round && Journal) Journal->Record({EFOLDCombatEvent::End, Round, {}, {}});
	Tactics = nullptr;
}

void UFOLDCombatSubsystem::Deinitialize()
{
	Stop();
	Super::Deinitialize();
}
