#include "Combat/FOLDCombatComponent.h"

#include "Character/FOLDCharacterInstance.h"
#include "Combat/FOLDCombatRules.h"
#include "GameplayActors/FOLDCharacter.h"

UFOLDCharacterInstance* UFOLDCombatComponent::Character() const
{
	const auto* Actor = Cast<AFOLDCharacter>(GetOwner());
	return Actor ? Actor->CharacterExtension->GetCharacterInstance() : nullptr;
}

int32 UFOLDCombatComponent::Severity(EFOLDConditionType Type, EFOLDBodyPart Part) const
{
	const auto* Instance = Character();
	if (!Instance) return 0;
	for (const auto& Effect : Instance->Snapshot.Conditions)
		if (Effect.Type == Type && (Type != EFOLDConditionType::Crippled || Effect.Part == Part)) return Effect.Severity;
	return 0;
}

void UFOLDCombatComponent::ApplyCondition(FFOLDConditionState Effect)
{
	auto* Instance = Character();
	if (!Instance || !Effect.IsValid()) return;
	if (Effect.Type != EFOLDConditionType::Crippled) Effect.Part = EFOLDBodyPart::Torso;
	auto& Effects = Instance->Snapshot.Conditions;
	for (auto& Existing : Effects)
	{
		if (Existing.Type != Effect.Type || Existing.Part != Effect.Part) continue;
		Existing.Severity = FMath::Max(Existing.Severity, Effect.Severity);
		Existing.RemainingTurns = Existing.RemainingTurns < 0 || Effect.RemainingTurns < 0
			? -1 : FMath::Max(Existing.RemainingTurns, Effect.RemainingTurns);
		return;
	}
	Effects.Add(Effect);
}

void UFOLDCombatComponent::Cure(EFOLDConditionType Type)
{
	if (auto* Instance = Character())
		Instance->Snapshot.Conditions.RemoveAll([Type](const FFOLDConditionState& State) { return State.Type == Type; });
}

bool UFOLDCombatComponent::TreatInjury(EFOLDBodyPart Part)
{
	auto* Instance = Character();
	return Instance && Instance->Snapshot.Conditions.RemoveAll([Part](const FFOLDConditionState& State)
	{
		return State.Type == EFOLDConditionType::Crippled && State.Part == Part;
	}) > 0;
}

int32 UFOLDCombatComponent::MovementPenalty() const
{
	const int32 Legs = int32(Severity(EFOLDConditionType::Crippled, EFOLDBodyPart::LeftLeg) > 0)
		+ int32(Severity(EFOLDConditionType::Crippled, EFOLDBodyPart::RightLeg) > 0);
	return Legs * FMath::Clamp(GetDefault<UFOLDCombatRules>()->LegCost, 0, 100);
}

int32 UFOLDCombatComponent::AccuracyPenalty() const
{
	const auto* Rules = GetDefault<UFOLDCombatRules>();
	const int32 Arms = int32(Severity(EFOLDConditionType::Crippled, EFOLDBodyPart::LeftArm) > 0)
		+ int32(Severity(EFOLDConditionType::Crippled, EFOLDBodyPart::RightArm) > 0);
	return Arms * FMath::Clamp(Rules->ArmPenalty, 0, 100) + Severity(EFOLDConditionType::Addiction)
		+ (Severity(EFOLDConditionType::Blind) ? FMath::Clamp(Rules->BlindPenalty, 0, 100) : 0);
}

bool UFOLDCombatComponent::BeginTurn()
{
	auto* Instance = Character();
	if (!Instance) return false;
	const auto Stats = Instance->ReadStats();
	auto Exposure = [this](EFOLDConditionType Type, int32 Resistance)
	{
		return FMath::DivideAndRoundUp(Severity(Type) * (100 - FMath::Clamp(Resistance, 0, 100)), 100);
	};
	const int32 Damage = Exposure(EFOLDConditionType::Poison, Stats.PoisonResistance)
		+ Exposure(EFOLDConditionType::Radiation, Stats.RadiationResistance);
	const bool bAwake = Severity(EFOLDConditionType::Unconscious) == 0;
	if (Damage > 0)
	{
		auto* ASC = GetOwner()->FindComponentByClass<UFOLDAbilitySystemComponent>();
		if (ASC) ASC->ApplyHealthDelta(GetOwner(), -float(Damage));
	}
	return bAwake;
}

void UFOLDCombatComponent::EndTurn()
{
	auto* Instance = Character();
	if (!Instance) return;
	auto& Conditions = Instance->Snapshot.Conditions;
	for (auto& Effect : Conditions)
		if (Effect.RemainingTurns > 0) --Effect.RemainingTurns;
	Conditions.RemoveAll([](const FFOLDConditionState& State) { return State.RemainingTurns == 0; });
}
