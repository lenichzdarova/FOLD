#include "Combat/FOLDCombatSubsystem.h"

#include "AI/FOLDTactics.h"
#include "Combat/FOLDCombatRules.h"
#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/World.h"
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
	Journal->Record({EFOLDCombatEvent::Join, GetRound(), Character->GetName(), {}});
	return true;
}

bool UFOLDCombatSubsystem::IsHostile(const AActor* First, const AActor* Second) const
{
	const auto* A = Find(First);
	const auto* B = Find(Second);
	return A && B && A->bNPC != B->bNPC;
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
	return !bChanging && !bAttacking && (!Encounter || (GetActive() == Actor && IsCombatant(GetActive())));
}

void UFOLDCombatSubsystem::NextTurn()
{
	TGuardValue<bool> Guard(bChanging, true);
	if (auto* Previous = GetActive())
	{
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
	bNPCActed = false;
	TurnStarted = GetWorld()->GetTimeSeconds();
	auto* Active = GetActive();
	Active->Combat->bTakingTurn = true;
	UFOLDActionPointSet::Refill(*Active->GetAbilitySystemComponent());
	if (GetActive() == Active) Journal->Record({EFOLDCombatEvent::Turn, GetRound(), Active->GetName(), {}});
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
	if (!IsCombatant(Active) || !BothSidesAlive())
	{
		NextTurn();
		return;
	}
	if (!Find(Active)->bNPC) return;
	// Never let an interrupted path task hold the encounter indefinitely.
	if (Active->Actions->GetActiveID().IsValid() && GetWorld()->GetTimeSeconds() - TurnStarted < GetDefault<UFOLDCombatRules>()->ActionTimeout) return;
	if (bNPCActed)
	{
		NextTurn();
		return;
	}
	TArray<AFOLDCharacter*> Candidates;
	for (const auto& Entry : Encounter->Order)
	{
		if (!Entry.bNPC && IsCombatant(Entry.Character.Get())) Candidates.Add(Entry.Character.Get());
	}
	bNPCActed = true;
	Tactics->Act(*Active, Candidates);
}

EFOLDActionResult UFOLDCombatSubsystem::EvaluateAttack(AFOLDCharacter* Source, AFOLDCharacter* Target) const
{
	if (!HasEncounter() || !CanAct(Source) || !IsCombatant(Source)) return EFOLDActionResult::NotReady;
	if (!IsCombatant(Target) || !IsHostile(Source, Target)) return EFOLDActionResult::InvalidTarget;
	const auto* Rules = GetDefault<UFOLDCombatRules>();
	const auto AttackCost = Rules->AttackCost;
	const auto Damage = Rules->Damage;
	const auto AttackRange = Rules->AttackRange;
	if (AttackCost <= 0 || !FMath::IsFinite(Damage) || Damage <= 0.f
		|| !FMath::IsFinite(AttackRange) || AttackRange <= 0.f) return EFOLDActionResult::RequirementsNotMet;
	if (!FFOLDCostPlan(AttackCost).CanAfford(*Source->GetAbilitySystemComponent()))
		return EFOLDActionResult::NotEnoughActionPoints;
	if (Source->GetDistanceTo(Target) > AttackRange) return EFOLDActionResult::OutOfRange;
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(Source);
	Query.AddIgnoredActor(Target);
	if (GetWorld()->LineTraceTestByChannel(Source->GetActorLocation(), Target->GetActorLocation(), ECC_Visibility, Query))
		return EFOLDActionResult::OutOfRange;
	return EFOLDActionResult::Success;
}

EFOLDActionResult UFOLDCombatSubsystem::Attack(AFOLDCharacter* Source, AFOLDCharacter* Target)
{
	const auto Result = EvaluateAttack(Source, Target);
	if (Result != EFOLDActionResult::Success) return Result;
	TGuardValue<bool> Guard(bAttacking, true);
	auto* ASC = CastChecked<UFOLDAbilitySystemComponent>(Source->GetAbilitySystemComponent());
	const bool bApplied = FFOLDCostPlan::TrySpendForAction(*ASC, GetDefault<UFOLDCombatRules>()->AttackCost, [this, ASC, Source, Target]()
	{
		// Attribute listeners can end combat or remove a participant during the debit.
		return GetActive() == Source && IsCombatant(Source) && IsCombatant(Target)
			&& ASC->ApplyHealthDelta(Target, -GetDefault<UFOLDCombatRules>()->Damage);
	});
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
