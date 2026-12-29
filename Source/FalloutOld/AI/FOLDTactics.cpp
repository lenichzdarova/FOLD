#include "AI/FOLDTactics.h"
#include "Actions/FOLDActionComponent.h"

#include "AIController.h"
#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Combat/FOLDAttackOptions.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/World.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Navigation/FOLDNavigationSubsystem.h"

namespace
{
	struct FDecision
	{
		FFOLDActionRequest Command;
		float Score = 0.f;

		void Consider(const FFOLDActionRequest& Option, float Utility)
		{
			if (Utility <= Score) return;
			Score = Utility;
			Command = Option;
		}
	};

	float HealthOf(const AFOLDCharacter& Actor)
	{
		return Actor.GetAbilitySystemComponent()->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute());
	}
}

bool UFOLDTactics::Act(AFOLDCharacter& Agent, const TArray<AFOLDCharacter*>& Enemies, const TArray<AFOLDCharacter*>& Allies)
{
	auto* Controller = Cast<AAIController>(Agent.GetController());
	const auto* Nav = Agent.GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>();
	const auto* Combat = Agent.GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	const auto* Instance = Agent.CharacterExtension->GetCharacterInstance();
	if (!Controller || !Nav || !Combat || !Instance || !Nav->GetCellSize()) return false;
	const auto* Policy = Instance->GetDefinition()
		? Cast<UFOLDTacticsFragment>(Instance->GetDefinition()->FindFragment(UFOLDTacticsFragment::StaticClass())) : nullptr;
	if (!Policy) Policy = GetDefault<UFOLDTacticsFragment>();
	auto& Last = Memory.FindOrAdd(&Agent);
	const int32 Round = Combat->GetRound();
	const auto* ASC = Agent.GetAbilitySystemComponent();
	const int32 Budget = FFOLDCostPlan::AvailableActionPoints(*ASC);
	if (Budget <= 0) return false;

	const float Cell = Nav->GetCellSize();
	const float MaxHealth = ASC->GetNumericAttribute(UFOLDHealthSet::GetMaxHealthAttribute());
	const float Health = HealthOf(Agent) / FMath::Max(1.f, MaxHealth);
	float Morale = Health;
	for (const auto* Ally : Allies)
		if (Ally != &Agent && Agent.GetDistanceTo(Ally) <= Cell * Policy->SupportRadius) Morale += Policy->SupportPerAlly;
	const bool bRetreat = Morale < Policy->RetreatHealth;

	FDecision Best;
	auto Consider = [&](EFOLDCombatAction Action, AFOLDCharacter* Target, float Value, UFOLDItemInstance* Item = nullptr)
	{
		FFOLDActionRequest Request;
		Request.ActionTag = FOLDTags::Attack;
		Request.Combat.Action = Action;
		Request.Combat.Item = Item;
		if (Target) Request.Hit = FHitResult(Target, nullptr, Target->GetActorLocation(), FVector::UpVector);
		const auto Preview = Combat->Preview(&Agent, Target, Request.Combat);
		if (Preview.Result != EFOLDActionResult::Success || Preview.Cost <= 0) return;
		if (Target)
		{
			const float Damage = FMath::Min(float(Preview.DamageOnHit), HealthOf(*Target));
			const float Finish = Damage >= HealthOf(*Target) ? Policy->FinishBonus : 0.f;
			Value = (Damage + Finish) * (Preview.Chance / 100.f) * Policy->Aggression;
		}
		// Prefer a sequence of affordable attacks over a single expensive shot.
		Best.Consider(Request, Value * (Budget / Preview.Cost));
	};

	const auto& Inventory = *Instance->Inventory;
	const auto& Gear = Inventory.Gear();
	auto* Held = Gear.Weapon();
	const auto* Weapon = UFOLDWeaponUserComponent::ActiveWeapon(Agent);
	const FFOLDAttackOptions Attacks(Agent);
	float Nearest = Policy->SightRadius * Cell;
	for (auto* Enemy : Enemies)
	{
		const float Distance = Agent.GetDistanceTo(Enemy);
		if (Distance > Policy->SightRadius * Cell || !Controller->LineOfSightTo(Enemy)) continue;
		if (Distance <= Nearest)
		{
			Nearest = Distance;
			Last.Position = Enemy->GetActorLocation();
			Last.LastRound = Round;
		}
		for (const auto* Mode : Attacks.Modes()) Consider(Mode->Action, Enemy, 0.f);
	}

	if (Health < 1.f)
	{
		for (const auto& Item : Inventory.Items())
		{
			const auto* Use = Item->Fragment<UFOLDConsumableFragment>();
			if (Use && Use->Healing > 0) Consider(EFOLDCombatAction::Use, nullptr,
				FMath::Min(float(Use->Healing), (1.f - Health) * MaxHealth), Item);
		}
	}
	if (Weapon && Held->GetRounds() == 0) Consider(EFOLDCombatAction::Reload, nullptr, Policy->ReloadValue);
	if (Inventory.SupportsWeapons() && Last.SwitchedRound != Round && Best.Score <= Policy->ReloadValue)
	{
		auto* Other = Gear.InSlot(Gear.OtherHand());
		if (Other && Other->Fragment<UFOLDWeaponFragment>()) Consider(EFOLDCombatAction::SwitchHand, nullptr, Policy->ReloadValue);
		for (const auto& Item : Inventory.Items())
			if (Item->Fragment<UFOLDWeaponFragment>() && !Held) Consider(EFOLDCombatAction::Equip, nullptr, Policy->ReloadValue, Item);
	}

	if (Last.LastRound >= 0 && Round - Last.LastRound <= Policy->MemoryRounds && Budget >= Nav->GetStepCost(Agent))
	{
		const FVector Origin = Agent.GetActorLocation();
		const double Before = FVector::Dist2D(Origin, Last.Position);
		for (int32 X = -1; X <= 1; ++X)
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			if (!X && !Y) continue;
			FFOLDActionRequest Move;
			Move.ActionTag = FOLDTags::MoveToLocation;
			Move.Hit.Location = Origin + FVector(X * Cell, Y * Cell, 0.);
			const double Gain = (Before - FVector::Dist2D(Move.Hit.Location, Last.Position)) / Cell;
			const float Score = bRetreat ? -float(Gain) * Budget : float(Gain) * Policy->MovementValue;
			if (Score > Best.Score && Agent.Actions->Evaluate(Move) == EFOLDActionResult::Success) Best.Consider(Move, Score);
		}
	}
	if (!Best.Command.ActionTag.IsValid()) return false;
	if (Best.Command.Combat.Action == EFOLDCombatAction::SwitchHand) Last.SwitchedRound = Round;
	Agent.Actions->Submit(Best.Command);
	return true;
}
