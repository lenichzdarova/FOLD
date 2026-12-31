#include "Actions/FOLDTreatment.h"

#include "Actions/FOLDActionComponent.h"
#include "Core/FOLDLog.h"
#include "Character/FOLDCharacterInstance.h"
#include "Core/Misc/FOLDStatics.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "World/FOLDWorldState.h"

const UFOLDClinicFragment* FOLDTreatment::Clinic(AFOLDCharacter* Provider)
{
	const auto* Person = IsValid(Provider) ? Provider->CharacterExtension->GetCharacterInstance() : nullptr;
	const auto* Party = Person ? UFOLDStatics::GetPlayerParty(Provider) : nullptr;
	if (!Party || Provider->Health->bDead || Party->ContainsMember(Person->GetInstanceID())) return nullptr;
	const auto* Type = Person->GetDefinition();
	return Type ? Cast<UFOLDClinicFragment>(Type->FindFragment(UFOLDClinicFragment::StaticClass())) : nullptr;
}

TArray<EFOLDBodyPart> FOLDTreatment::Injuries(AFOLDCharacter& Actor)
{
	TArray<EFOLDBodyPart> Parts;
	if (const auto* Person = Actor.CharacterExtension->GetCharacterInstance())
		for (const auto& Condition : Person->Snapshot.Conditions)
			if (Condition.Type == EFOLDConditionType::Crippled) Parts.AddUnique(Condition.Part);
	return Parts;
}

int32 FOLDTreatment::MissingHP(AFOLDCharacter& Actor)
{
	const auto* ASC = Actor.GetAbilitySystemComponent();
	const auto* Health = ASC ? ASC->GetSet<UFOLDHealthSet>() : nullptr;
	return Health && Health->GetCurrentHealth() > 0 ?
		FMath::Max(0, FMath::CeilToInt(Health->GetMaxHealth() - Health->GetCurrentHealth())) : 0;
}

bool FOLDTreatment::Succeeds(int32 Roll, int32 Chance)
{
	return Roll >= 1 && Roll <= Chance && Roll <= 100;
}

EFOLDActionResult FOLDTreatment::Check(AFOLDCharacter& Actor, const FFOLDActionRequest& Order,
	const FFOLDTargetRule& Rule, FFOLDActionPreview& View)
{
	auto* Patient = Cast<AFOLDCharacter>(Order.Hit.GetActor());
	auto* Source = Actor.CharacterExtension->GetCharacterInstance();
	auto* Person = Patient ? Patient->CharacterExtension->GetCharacterInstance() : nullptr;
	auto* Clock = Actor.GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>();
	const bool bAid = Rule.Operation == EFOLDTargetOperation::FirstAid;
	if (!Person || !Source || !Clock || !Rule.Supports(Patient)
		|| (!bAid && !Patient->Combat->Severity(EFOLDConditionType::Crippled, Order.Zone)))
	{
		View.Reason = bAid ? TEXT("Нет ран для перевязки") : TEXT("Выберите травму");
		return EFOLDActionResult::InvalidTarget;
	}
	View.Minutes = Rule.Minutes;
	const int64 Now = Clock->GetMinutes();
	if (Rule.Minutes <= 0 || Now > MAX_int64 - Rule.Minutes || (bAid && Rule.RestoreHP <= 0))
		return EFOLDActionResult::NotReady;
	if (!Order.Provider.IsExplicitlyNull())
	{
		auto* Provider = Cast<AFOLDCharacter>(Order.Provider.Get());
		const auto* Service = Clinic(Provider);
		const auto* Party = UFOLDStatics::GetPlayerParty(&Actor);
		auto* Talk = Actor.GetWorld()->GetSubsystem<UFOLDDialogueSubsystem>();
		if (!Service || !Service->Payment || !Talk || !Talk->IsPair(&Actor, Provider)
			|| !Party || !Party->ContainsMember(Person->GetInstanceID()) || !Party->ContainsMember(Source->GetInstanceID())
			|| UFOLDStatics::PartyActor(&Actor, Person->GetInstanceID()) != Patient
			|| !FOLDInteraction::InReachFrom(Provider, Patient, Provider->GetActorLocation(), Rule.Range)
			|| !FOLDInteraction::InReachFrom(&Actor, Provider, Actor.GetActorLocation(), Rule.Range))
			return EFOLDActionResult::InvalidTarget;
		View.Chance = 100;
		View.UnitsConsumed = Service->Fees.FindRef(Rule.Action);
		if (!Source->Inventory->CanConsume(Service->Payment, View.UnitsConsumed))
		{
			View.Reason = TEXT("Не хватает для оплаты");
			return EFOLDActionResult::RequirementsNotMet;
		}
		return EFOLDActionResult::Success;
	}
	View.Chance = FMath::Clamp(Source->ReadStats().Skills.FindRef(Rule.Action) + Rule.Bonus, 5, 95);
	View.Attempts = Person->Snapshot.Treatment.FindRef(Rule.Action).Left(Now, Rule.Limit);
	if (View.Attempts <= 0 || Rule.Interval <= 0 || Now > MAX_int64 - Rule.Interval)
	{
		View.Reason = TEXT("Попытки исчерпаны");
		return EFOLDActionResult::RequirementsNotMet;
	}
	return EFOLDActionResult::Success;
}

EFOLDActionResult FOLDTreatment::Apply(AFOLDCharacter& Actor, const FFOLDActionRequest& Order,
	const FFOLDTargetRule& Rule, const FFOLDActionPreview& View)
{
	auto* Patient = CastChecked<AFOLDCharacter>(Order.Hit.GetActor());
	auto* Clock = Actor.GetGameInstance()->GetSubsystem<UFOLDWorldStateSubsystem>();
	const auto* ClinicData = Clinic(Cast<AFOLDCharacter>(Order.Provider.Get()));
	auto ApplyEffect = [&]
	{
		if (Rule.Operation == EFOLDTargetOperation::Surgery) return Patient->Combat->TreatInjury(Order.Zone);
		const int32 Heal = Healing(Rule.RestoreHP, MissingHP(*Patient));
		return Heal > 0 && CastChecked<UFOLDAbilitySystemComponent>(Actor.GetAbilitySystemComponent())->ApplyHealthDelta(Patient, Heal);
	};

	bool bApplied = false;
	if (!Order.Provider.IsExplicitlyNull())
	{
		auto* Bag = Actor.CharacterExtension->GetCharacterInstance()->Inventory.Get();
		if (!ClinicData || !Bag->PayFor(ClinicData->Payment, View.UnitsConsumed, ApplyEffect))
			return EFOLDActionResult::RequirementsNotMet;
		bApplied = true;
	}
	else
	{
		auto& Window = Patient->CharacterExtension->GetCharacterInstance()->Snapshot.Treatment.FindOrAdd(Rule.Action);
		if (!Window.Record(Clock->GetMinutes(), Rule.Limit, Rule.Interval)) return EFOLDActionResult::RequirementsNotMet;
		const int32 Roll = FMath::RandRange(1,100);
		bApplied = Succeeds(Roll, View.Chance) && ApplyEffect();
		UE_LOG(LogFOLDAction, Log, TEXT("Treatment %s %s zone=%d roll=%d chance=%d applied=%d"),
			*Order.RequestID.ToString(), *Rule.Action.ToString(), int32(Order.Zone), Roll, View.Chance, bApplied);
	}
	verify(Clock->Advance(View.Minutes));
	return bApplied ? EFOLDActionResult::Success : EFOLDActionResult::AttemptFailed;
}
