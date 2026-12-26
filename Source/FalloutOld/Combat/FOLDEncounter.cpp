#include "Combat/FOLDEncounter.h"

#include "AI/FOLDTactics.h"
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

bool UFOLDEncounter::Start(const TArray<AFOLDCharacter*>& Allies, const TArray<AFOLDCharacter*>& Opponents)
{
	return TryStart(Allies, Opponents, []() { return true; }) == EFOLDEncounterStart::Started;
}

EFOLDEncounterStart UFOLDEncounter::TryStart(const TArray<AFOLDCharacter*>& Allies,
	const TArray<AFOLDCharacter*>& Opponents, TFunctionRef<bool()> Prepare)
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
			Participants.Add(FParticipant{ Member, Instance->ReadStats().Sequence, bNPC });
		}
		return true;
	};
	if (Allies.IsEmpty() || !AddTeam(Allies, false)) return EFOLDEncounterStart::InvalidAllies;
	if (Opponents.IsEmpty() || !AddTeam(Opponents, true)) return EFOLDEncounterStart::InvalidOpponents;
	Participants.StableSort([](const FParticipant& A, const FParticipant& B) { return A.Initiative > B.Initiative; });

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

	Order = MoveTemp(Participants);
	Modes->OnModeChanged.AddUniqueDynamic(this, &UFOLDEncounter::OnModeChanged);
	Tactics = NewObject<UFOLDTactics>(this);
	GetWorld()->GetTimerManager().SetTimer(Timer, this, &UFOLDEncounter::UpdateTurn, 0.25f, true);
	NextTurn();
	return HasEncounter() ? EFOLDEncounterStart::Started : EFOLDEncounterStart::Interrupted;
}

AFOLDCharacter* UFOLDEncounter::GetActive() const
{
	return Order.IsValidIndex(Current) ? Order[Current].Character.Get() : nullptr;
}

const UFOLDEncounter::FParticipant* UFOLDEncounter::Find(const AActor* Actor) const
{
	return IsValid(Actor) ? Order.FindByPredicate([Actor](const FParticipant& Entry)
	{
		return Entry.Character.Get() == Actor;
	}) : nullptr;
}

bool UFOLDEncounter::IsHostile(const AActor* First, const AActor* Second) const
{
	const auto* A = Find(First);
	const auto* B = Find(Second);
	return A && B && A->bNPC != B->bNPC;
}

bool UFOLDEncounter::BothSidesAlive() const
{
	bool bAlly = false;
	bool bOpponent = false;
	for (const auto& Entry : Order)
	{
		if (!IsCombatant(Entry.Character.Get())) continue;
		if (Entry.bNPC) bOpponent = true;
		else bAlly = true;
	}
	return bAlly && bOpponent;
}

bool UFOLDEncounter::CanAct(const AActor* Actor) const
{
	return !bChanging && !bAttacking && (Order.IsEmpty() || (GetActive() == Actor && IsCombatant(GetActive())));
}

void UFOLDEncounter::NextTurn()
{
	TGuardValue<bool> Guard(bChanging, true);
	if (auto* Previous = GetActive()) Previous->Actions->CancelActive();
	if (Order.IsEmpty()) return;
	if (!BothSidesAlive())
	{
		GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->SetMode(EFOLDPlayMode::Exploration);
		return;
	}
	do { Current = (Current + 1) % Order.Num(); } while (!IsCombatant(GetActive()));
	bNPCActed = false;
	TurnStarted = GetWorld()->GetTimeSeconds();
	auto* Active = GetActive();
	auto* ASC = Active->GetAbilitySystemComponent();
	ASC->SetNumericAttributeBase(UFOLDActionPointSet::GetCurrentPointsAttribute(),
		ASC->GetNumericAttributeBase(UFOLDActionPointSet::GetMaxPointsAttribute()));
	if (GetActive() == Active) OnTurnChanged.Broadcast(Active);
}

bool UFOLDEncounter::EndTurn(AFOLDCharacter* Character)
{
	if (!Character || GetActive() != Character || !CanAct(Character)) return false;
	NextTurn();
	return true;
}

void UFOLDEncounter::UpdateTurn()
{
	if (bChanging || bAttacking || Order.IsEmpty()) return;
	auto* Active = GetActive();
	if (!IsCombatant(Active) || !BothSidesAlive())
	{
		NextTurn();
		return;
	}
	if (!Order[Current].bNPC) return;
	// Never let an interrupted path task hold the encounter indefinitely.
	if (Active->Actions->GetActiveID().IsValid() && GetWorld()->GetTimeSeconds() - TurnStarted < 15.) return;
	if (bNPCActed)
	{
		NextTurn();
		return;
	}
	TArray<AFOLDCharacter*> Candidates;
	for (const auto& Entry : Order)
	{
		if (!Entry.bNPC && IsCombatant(Entry.Character.Get())) Candidates.Add(Entry.Character.Get());
	}
	bNPCActed = true;
	Tactics->Act(*Active, Candidates);
}

EFOLDActionResult UFOLDEncounter::EvaluateAttack(AFOLDCharacter* Source, AFOLDCharacter* Target) const
{
	if (!HasEncounter() || !CanAct(Source) || !IsCombatant(Source)) return EFOLDActionResult::NotReady;
	if (!IsCombatant(Target) || !IsHostile(Source, Target)) return EFOLDActionResult::InvalidTarget;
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

EFOLDActionResult UFOLDEncounter::Attack(AFOLDCharacter* Source, AFOLDCharacter* Target)
{
	const auto Result = EvaluateAttack(Source, Target);
	if (Result != EFOLDActionResult::Success) return Result;
	TGuardValue<bool> Guard(bAttacking, true);
	auto* ASC = CastChecked<UFOLDAbilitySystemComponent>(Source->GetAbilitySystemComponent());
	const bool bApplied = FFOLDCostPlan::TrySpendForAction(*ASC, AttackCost, [this, ASC, Source, Target]()
	{
		// Attribute listeners can end combat or remove a participant during the debit.
		return GetActive() == Source && IsCombatant(Source) && IsCombatant(Target)
			&& ASC->ApplyHealthDelta(Target, -Damage);
	});
	return bApplied ? EFOLDActionResult::Success : EFOLDActionResult::Failed;
}

void UFOLDEncounter::OnModeChanged(EFOLDPlayMode PreviousMode, EFOLDPlayMode NewMode)
{
	if (NewMode == EFOLDPlayMode::Exploration)
	{
		Stop();
		OnTurnChanged.Broadcast(nullptr);
	}
}

void UFOLDEncounter::Stop()
{
	GetWorld()->GetTimerManager().ClearTimer(Timer);
	if (auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>())
		Modes->OnModeChanged.RemoveDynamic(this, &UFOLDEncounter::OnModeChanged);
	Order.Reset();
	Current = INDEX_NONE;
	Tactics = nullptr;
}

void UFOLDEncounter::Deinitialize()
{
	Stop();
	Super::Deinitialize();
}
