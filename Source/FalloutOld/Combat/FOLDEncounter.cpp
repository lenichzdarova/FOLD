#include "Combat/FOLDEncounter.h"

#include "AI/FOLDTactics.h"
#include "Character/FOLDCharacterInstance.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/World.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "GameplayActors/FOLDCharacter.h"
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
	auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	if (bChanging || bAttacking || !Order.IsEmpty() || !Modes || Modes->IsApplyingMode()
		|| Allies.IsEmpty() || Opponents.IsEmpty()) return false;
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
			Participants.Add(FParticipant{ Member, Instance->Progression.Attributes.Initiative(), bNPC });
		}
		return true;
	};
	if (!AddTeam(Allies, false) || !AddTeam(Opponents, true)) return false;
	Participants.StableSort([](const FParticipant& A, const FParticipant& B) { return A.Initiative > B.Initiative; });

	if (!Modes->IsInCombat() && !Modes->SetMode(EFOLDPlayMode::Combat)) return false;
	Order = MoveTemp(Participants);
	Modes->OnModeChanged.AddUniqueDynamic(this, &UFOLDEncounter::OnModeChanged);
	Tactics = NewObject<UFOLDTactics>(this);
	GetWorld()->GetTimerManager().SetTimer(Timer, this, &UFOLDEncounter::UpdateTurn, 0.25f, true);
	for (auto* Member : Seen)
	{
		if (IsValid(Member)) Member->Actions->CancelActive();
	}
	if (!Order.IsEmpty()) NextTurn();
	return !Order.IsEmpty();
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
	if (!CanAct(Source) || !IsCombatant(Source)) return EFOLDActionResult::NotReady;
	if (!IsCombatant(Target) || !IsHostile(Source, Target)) return EFOLDActionResult::InvalidTarget;
	if (AttackCost <= 0 || !FMath::IsFinite(Damage) || Damage <= 0.f
		|| !FMath::IsFinite(AttackRange) || AttackRange <= 0.f) return EFOLDActionResult::RequirementsNotMet;
	if (FFOLDCostPlan::AvailableActionPoints(*Source->GetAbilitySystemComponent()) < AttackCost)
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
	const auto Points = UFOLDActionPointSet::GetCurrentPointsAttribute();
	const float Before = ASC->GetNumericAttributeBase(Points);
	ASC->SetNumericAttributeBase(Points, Before - AttackCost);
	if (!IsValid(ASC) || GetActive() != Source || !IsCombatant(Target) || !ASC->ApplyHealthDelta(Target, -Damage))
	{
		if (IsValid(ASC)) ASC->SetNumericAttributeBase(Points, Before);
		return EFOLDActionResult::Failed;
	}
	return EFOLDActionResult::Success;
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
