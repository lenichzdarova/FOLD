#include "Combat/FOLDCombatPlan.h"

#include "Character/FOLDCharacterInstance.h"
#include "Combat/FOLDCombatRules.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Core/FOLDGameplayTags.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDLoadout.h"
#include "Items/FOLDItemFragments.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "Rules/FOLDRuleScope.h"
#include "Engine/World.h"

namespace
{
	using EPlanAction = EFOLDCombatAction;
	using EPlanResult = EFOLDActionResult;
}

int32 FFOLDCombatPlan::ArmorClass(const UFOLDCharacterInstance& Character)
{
	const auto* Suit = Character.Inventory->GetEquipped(FOLDTags::BodyArmor);
	const auto* Armor = Suit ? Suit->Fragment<UFOLDArmorFragment>() : nullptr;
	return FMath::Clamp(Character.ReadStats().ArmorClass, 0, 1000)
		+ (Armor ? FMath::Clamp(Armor->ArmorClass, 0, 1000) : 0);

	bool ValidMode(const FFOLDAttackMode& Mode)
	{
		return Mode.Action >= EPlanAction::Unarmed && Mode.Action <= EPlanAction::Throw
			&& Mode.Skill.IsValid() && Mode.Cost > 0 && Mode.MinDamage >= 0
			&& Mode.MaxDamage >= Mode.MinDamage && Mode.MaxDamage <= 100000
			&& FMath::IsWithinInclusive(Mode.Projectiles, 1, 100)
			&& FMath::IsFinite(Mode.RangeInCells) && Mode.RangeInCells > 0.f;
	}
}

EFOLDActionResult FFOLDCombatPlan::Build(const UFOLDCombatSubsystem& Combat, AFOLDCharacter& Source,
	AFOLDCharacter* Target, const FFOLDCombatChoice& Choice)
{
	const auto* Rules = GetDefault<UFOLDCombatRules>();
	auto* Instance = Source.CharacterExtension->GetCharacterInstance();
	if (!Instance || !Instance->Inventory) return EPlanResult::NotReady;
	const auto& Inventory = *Instance->Inventory;
	Command = Choice;
	Weapon = Inventory.Gear().Weapon();
	const auto* Gun = Weapon ? Weapon->Fragment<UFOLDWeaponFragment>() : nullptr;
	auto Ready = [this](int32 Points, bool bAllowed)
	{
		Cost = Points;
		return bAllowed && Points > 0 ? EPlanResult::Success : EPlanResult::RequirementsNotMet;
	};

	switch (Choice.Action)
	{
	case EPlanAction::SwitchHand:
		return Ready(Rules->SwitchCost, true);
	case EPlanAction::Equip:
		return Ready(Rules->EquipCost, Inventory.CanEquipIn(Choice.Item, Choice.Slot));
	case EPlanAction::Unequip:
		return Ready(Rules->EquipCost, Inventory.GetEquipped(Choice.Slot) != nullptr);
	case EPlanAction::Reload:
		return Ready(Gun ? Gun->ReloadCost : 0, Inventory.ReloadAmount() > 0);
	case EPlanAction::Use:
	{
		if (!Inventory.CanUse(Choice.Item)) return EPlanResult::InvalidTarget;
		const auto* Use = Choice.Item->Fragment<UFOLDConsumableFragment>();
		const auto* Type = CastChecked<UFOLDItemDefinition>(Choice.Item->GetDefinition());
		return Ready(Use ? Use->Cost : 0, Use && Inventory.CanConsume(Type, 1));
	}
	default:
		break;
	}

	if (!Combat.HasEncounter() || !IsValid(Target) || Target->IsActorBeingDestroyed() || Target->Health->bDead
		|| !Combat.IsHostile(&Source, Target) || !Target->CharacterExtension->GetCharacterInstance())
		return EPlanResult::InvalidTarget;
	if (Choice.Action == EPlanAction::Unarmed || (!Weapon && Choice.Action == EPlanAction::Default))
	{
		Mode = Rules->Unarmed;
		if (Mode.Action != EPlanAction::Unarmed) return EPlanResult::RequirementsNotMet;
	}
	else
	{
		const auto* Selected = Gun ? Gun->Modes.FindByPredicate([&Choice](const FFOLDAttackMode& Entry)
		{
			return Choice.Action == EPlanAction::Default || Choice.Action == Entry.Action;
		}) : nullptr;
		if (!Selected) return EPlanResult::RequirementsNotMet;
		Mode = *Selected;
	}
	Command.Action = Mode.Action;
	if (!ValidMode(Mode) || (Mode.Action == EPlanAction::Aimed && !Rules->Zones.Contains(Choice.Part)))
		return EPlanResult::RequirementsNotMet;
	if (Mode.Action == EPlanAction::Throw)
	{
		FFOLDRuleScope Scope(Instance);
		if (!Weapon || Weapon->GetRounds() || !CastChecked<UFOLDItemDefinition>(Weapon->GetDefinition())
			->Allows(EFOLDItemOperation::Consume, Scope)) return EPlanResult::RequirementsNotMet;
	}
	else if (Mode.Action != EPlanAction::Melee && Mode.Action != EPlanAction::Unarmed)
	{
		if (!Gun || !Gun->Ammunition || Weapon->GetRounds() < Mode.Projectiles) return EPlanResult::RequirementsNotMet;
	}
	const auto* Navigation = Source.GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>();
	if (!Navigation || Navigation->GetCellSize() <= 0.f) return EPlanResult::NotReady;
	const float Cells = Source.GetDistanceTo(Target) / Navigation->GetCellSize();
	if (!FMath::IsFinite(Cells) || Cells > Mode.RangeInCells) return EPlanResult::OutOfRange;
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(&Source);
	Query.AddIgnoredActor(Target);
	if (Source.GetWorld()->LineTraceTestByChannel(Source.GetActorLocation(), Target->GetActorLocation(), ECC_Visibility, Query))
		return EPlanResult::OutOfRange;
	Calculate(Source, *Target, FMath::FloorToInt(Cells));
	return Ready(Mode.Cost, true);
}

void FFOLDCombatPlan::Calculate(const AFOLDCharacter& Source, const AFOLDCharacter& Target, int32 Distance)
{
	const auto* Attacker = Source.CharacterExtension->GetCharacterInstance();
	const auto* Defender = Target.CharacterExtension->GetCharacterInstance();
	const auto Offense = Attacker->ReadStats();
	const auto* Rules = GetDefault<UFOLDCombatRules>();
	Factors.Skill = Offense.Skills.FindRef(Mode.Skill);
	Factors.Accuracy = FMath::Clamp(Mode.Accuracy, -1000, 1000) - Source.Combat->AccuracyPenalty();
	Factors.ArmorClass = ArmorClass(*Defender);
	Factors.Distance = Distance;
	Factors.Perception = Offense.Attributes.Perception;
	Factors.StrengthDeficit = FMath::Max(0, FMath::Clamp(Mode.RequiredStrength, 0, 100) - Offense.Attributes.Strength);
	Factors.Luck = Offense.Attributes.Luck;
	Factors.CriticalChance = FMath::Clamp(Offense.CriticalChance, 0, 100);
	for (const auto& Pair : Rules->AccuracyPerRank)
	{
		const int32 Rank = FMath::Clamp(Attacker->Progression.PerkRanks.FindRef(Pair.Key), 0, 100);
		Factors.Accuracy += FMath::Clamp(Pair.Value, -100, 100) * Rank;
	}
	if (Mode.Action == EPlanAction::Aimed)
	{
		const auto& Zone = Rules->Zones.FindChecked(Command.Part);
		Factors.Accuracy -= FMath::Clamp(Zone.Penalty, 0, 100);
		Factors.CriticalChance += FMath::Clamp(Zone.CriticalBonus, 0, 100);
	}
	const auto* Suit = Defender->Inventory->GetEquipped(FOLDTags::BodyArmor);
	if (const auto* Armor = Suit ? Suit->Fragment<UFOLDArmorFragment>() : nullptr)
	{
		const auto Protection = Armor->Protection.FindRef(Mode.DamageType);
		Factors.Threshold = Protection.Threshold;
		Factors.Resistance = FMath::Clamp(Protection.Resistance, -100, 100);
	}
	if (Mode.Action == EPlanAction::Unarmed || Mode.Action == EPlanAction::Melee)
	{
		const int32 Bonus = FMath::Clamp(Offense.MeleeDamage, 0, 10000);
		Mode.MinDamage += Bonus;
		Mode.MaxDamage += Bonus;
	}
	else if (const auto* Gun = Weapon->Fragment<UFOLDWeaponFragment>(); Gun && Gun->Ammunition)
	{
		const auto* Ammo = Cast<UFOLDAmmunitionFragment>(Gun->Ammunition->FindFragment(UFOLDAmmunitionFragment::StaticClass()));
		if (Ammo)
		{
			Factors.ArmorClass += FMath::Clamp(Ammo->ArmorAdjustment, -100, 100);
			Factors.Resistance += FMath::Clamp(Ammo->ResistanceAdjustment, -100, 100);
			Factors.DamagePercent = Ammo->DamagePercent;
		}
	}
	const auto& Formula = Rules->Calculator();
	Chance = Formula.Chance(Factors, Rules->Weights());
	const int32 Mean = (Mode.MinDamage + Mode.MaxDamage) / 2;
	const auto Typical = Formula.Resolve(Factors, Rules->Weights(), 1, 101, Mean);
	ExpectedDamage = Typical.Damage * Mode.Projectiles;
}

bool FFOLDCombatPlan::ResolveAttack(AFOLDCharacter& Source, AFOLDCharacter& Target, FFOLDCombatEvent& Event) const
{
	auto& Inventory = *Source.CharacterExtension->GetCharacterInstance()->Inventory;
	if (Mode.Action == EPlanAction::Throw)
	{
		if (!Inventory.ThrowWeapon(Weapon)) return false;
	}
	else if (Mode.Action != EPlanAction::Melee && Mode.Action != EPlanAction::Unarmed && !Inventory.Fire(Weapon, Mode.Projectiles))
		return false;

	const auto* Rules = GetDefault<UFOLDCombatRules>();
	bool bHit = false;
	bool bFumble = false;
	for (int32 Index = 0; Index < Mode.Projectiles; ++Index)
	{
		const auto Result = Rules->Calculator().Resolve(Factors, Rules->Weights(), FMath::RandRange(1, 100),
			FMath::RandRange(1, 100), FMath::RandRange(Mode.MinDamage, Mode.MaxDamage));
		bHit |= Result.Hit;
		bFumble |= Result.Critical && !Result.Hit;
		Event.bCritical |= Result.Critical && Result.Hit;
		Event.Amount += Result.Damage;
	}
	Event.Kind = bHit ? EFOLDCombatEvent::Hit : EFOLDCombatEvent::Miss;
	auto* ASC = CastChecked<UFOLDAbilitySystemComponent>(Source.GetAbilitySystemComponent());
	if (bHit && IsValid(&Target))
	{
		for (const auto& Effect : Mode.OnHit) Target.Combat->ApplyCondition(Effect);
		if (Event.bCritical && Mode.Action == EPlanAction::Aimed)
			for (const auto& Effect : Rules->Zones.FindChecked(Command.Part).OnCritical) Target.Combat->ApplyCondition(Effect);
		if (Event.Amount > 0)
		{
			if (!ASC->ApplyHealthDelta(&Target, -float(Event.Amount))) Event.Amount = 0;
			else if (IsValid(&Target)) Target.Presentation->React();
		}
	}
	if (bFumble && IsValid(ASC) && Rules->FumbleDamage > 0)
	{
		if (!bHit) Event.bCritical = true;
		ASC->ApplyHealthDelta(&Source, -float(Rules->FumbleDamage));
	}
	return true;
}

bool FFOLDCombatPlan::Apply(AFOLDCharacter& Source, AFOLDCharacter* Target, UFOLDCombatLog* Journal, int32 Round) const
{
	auto& Inventory = *Source.CharacterExtension->GetCharacterInstance()->Inventory;
	FFOLDCombatEvent Event{EFOLDCombatEvent::Equip, Round, Source.CharacterName(), {}};
	switch (Command.Action)
	{
	case EPlanAction::Equip:
		if (!Inventory.EquipIn(Command.Item, Command.Slot)) return false;
		break;
	case EPlanAction::Unequip:
		if (!Inventory.Unequip(Command.Slot)) return false;
		break;
	case EPlanAction::SwitchHand:
		if (!Inventory.SwitchHand()) return false;
		Event.Kind = EFOLDCombatEvent::Switch;
		break;
	case EPlanAction::Reload:
		Event.Kind = EFOLDCombatEvent::Reload;
		Event.Amount = Inventory.ReloadAmount();
		if (!Inventory.Reload()) return false;
		break;
	case EPlanAction::Use:
	{
		const auto* Use = Command.Item->Fragment<UFOLDConsumableFragment>();
		if (!Use || !Inventory.Consume(CastChecked<UFOLDItemDefinition>(Command.Item->GetDefinition()), 1)) return false;
		Event.Kind = EFOLDCombatEvent::Use;
		for (auto Type : Use->Cures) Source.Combat->Cure(Type);
		for (const auto& Effect : Use->Conditions) Source.Combat->ApplyCondition(Effect);
		if (Use->Healing > 0)
			CastChecked<UFOLDAbilitySystemComponent>(Source.GetAbilitySystemComponent())->ApplyHealthDelta(&Source, float(Use->Healing));
		break;
	}
	default:
		if (!IsValid(Target)) return false;
		Event.Target = Target->CharacterName();
		if (!ResolveAttack(Source, *Target, Event)) return false;
	}
	if (Journal)
	{
		const bool bKilled = !Event.Target.IsEmpty() && IsValid(Target) && Target->Health->bDead;
		if (bKilled && IsValid(&Source))
		{
			auto* Defeated = Target->CharacterExtension->GetCharacterInstance();
			auto* Victor = Source.CharacterExtension->GetCharacterInstance();
			const auto* Type = Defeated ? Defeated->GetDefinition() : nullptr;
			const auto* Reward = Type ? Cast<UFOLDDefeatRewardFragment>(Type->FindFragment(UFOLDDefeatRewardFragment::StaticClass())) : nullptr;
			if (Victor && Reward) Reward->Grant(*Victor, *Defeated);
		}
		Journal->Record(Event);
		if (bKilled) Journal->Record({EFOLDCombatEvent::Death, Round, Event.Target, {}});
	}
	return true;
}
