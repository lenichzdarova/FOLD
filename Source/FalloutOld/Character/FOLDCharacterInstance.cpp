#include "Character/FOLDCharacterInstance.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Actions/FOLDActionPresentation.h"
#include "GameFramework/Actor.h"
#include "Character/FOLDPerkCatalog.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "GameplayAbilities/Attributes/FOLDSpecialSet.h"
#include "Rules/FOLDRuleScope.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "Items/FOLDItem.h"

FText UFOLDCharacterInstance::DisplayName() const
{
	const auto& Personal = Snapshot.Individual.Identity.Name;
	if (!Personal.IsEmpty()) return FText::AsCultureInvariant(Personal);
	const auto* Type = Cast<UFOLDCharacterDefinition>(GetDefinition());
	return Type ? Type->Name : FText::GetEmpty();
}

FFOLDCharacterIdentity UFOLDCharacterInstance::Identity() const
{
	auto Result = Snapshot.Individual.Identity;
	if (const auto* Type = Cast<UFOLDCharacterDefinition>(GetDefinition()))
	{
		if (Result.Name.IsEmpty()) Result.Name = Type->Name.ToString();
		if (!Result.Age) Result.Age = Type->Age;
		if (Result.Gender.IsNone()) Result.Gender = Type->Gender;
	}
	return Result;
}

FFOLDCharacterAppearance UFOLDCharacterInstance::Appearance() const
{
	const auto* Type = Cast<UFOLDCharacterDefinition>(GetDefinition());
	const auto& Personal = Snapshot.Individual.Appearance;
	return Type ? Personal.WithDefaults(Type->Appearance) : Personal;
}

FGameplayTagContainer UFOLDCharacterInstance::Traits() const
{
	const auto* Type = Cast<UFOLDCharacterDefinition>(GetDefinition());
	return Type && !Snapshot.Individual.bOverrideTraits ? Type->Traits : Snapshot.Individual.Traits;
}

void UFOLDCharacterInstance::Capture(const UAbilitySystemComponent& ASC)
{
	Snapshot.MaxHealth = ASC.GetNumericAttributeBase(UFOLDHealthSet::GetMaxHealthAttribute());
	Snapshot.Health = ASC.GetNumericAttributeBase(UFOLDHealthSet::GetCurrentHealthAttribute());
	Snapshot.MaxActionPoints = ASC.GetNumericAttributeBase(UFOLDActionPointSet::GetMaxPointsAttribute());
	// A temporary increase to the combat budget must not exceed the stored permanent cap.
	Snapshot.ActionPoints = FMath::Min(Snapshot.MaxActionPoints,
		ASC.GetNumericAttributeBase(UFOLDActionPointSet::GetCurrentPointsAttribute()));
}

void UFOLDCharacterInstance::Apply(UAbilitySystemComponent& ASC) const
{
	UFOLDSpecialSet::ApplyBase(ASC, EvaluateStats(nullptr).Attributes);
	ASC.SetNumericAttributeBase(UFOLDHealthSet::GetMaxHealthAttribute(), Snapshot.MaxHealth);
	ASC.SetNumericAttributeBase(UFOLDHealthSet::GetCurrentHealthAttribute(), Snapshot.Health);
	ASC.SetNumericAttributeBase(UFOLDActionPointSet::GetMaxPointsAttribute(), Snapshot.MaxActionPoints);
	ASC.SetNumericAttributeBase(UFOLDActionPointSet::GetCurrentPointsAttribute(), Snapshot.ActionPoints);
}

UFOLDCharacterInstance::UFOLDCharacterInstance()
{
	Inventory = CreateDefaultSubobject<UFOLDInventory>(TEXT("Inventory"));
}

bool UFOLDCharacterInstance::AddItem(UFOLDItemInstance* Item)
{
	return Inventory->Add(Item);
}

int64 UFOLDCharacterInstance::CountItems(const UFOLDItemDefinition* ItemType) const
{
	return Inventory->Count(ItemType);
}

bool UFOLDCharacterInstance::ConsumeItems(UFOLDItemDefinition* ItemType, int64 Amount)
{
	return Inventory->Consume(ItemType, Amount);
}

UAbilitySystemComponent* UFOLDCharacterInstance::FindLiveASC() const
{
	auto* Avatar = GetRepresentation();
	return IsValid(Avatar) ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Avatar, true) : nullptr;
}

FFOLDCharacterStats UFOLDCharacterInstance::ReadStats() const
{
	return EvaluateStats(FindLiveASC());
}

FFOLDCharacterStats UFOLDCharacterInstance::EvaluateStats(const UAbilitySystemComponent* ASC) const
{
	const auto* Type = Cast<UFOLDCharacterDefinition>(GetDefinition());
	return Calculate(Progression, Type ? Type->PerkCatalog.Get() : nullptr, Traits(), ASC);
}

FFOLDCharacterStats UFOLDCharacterInstance::Calculate(const FFOLDProgression& Sheet, const UFOLDPerkCatalog* Catalog,
	const FGameplayTagContainer& Selected, const UAbilitySystemComponent* ASC)
{
	FFOLDStatModifiers Modifiers;
	if (Catalog) Modifiers = Catalog->Collect(Selected, Sheet);

	FFOLDAttributes Effective = Sheet.Attributes;
	const auto* Special = ASC ? ASC->GetSet<UFOLDSpecialSet>() : nullptr;
	if (Special)
	{
		// The permanent bonuses are already included in the live base values.
		Effective = Special->Read();
	}
	else
	{
		auto ApplyBonus = [](int32& Value, int32 Bonus)
		{
			Value = static_cast<int32>(FMath::Clamp<int64>(int64(Value) + Bonus, 1, 10));
		};
		ApplyBonus(Effective.Strength, Modifiers.Special.Strength);
		ApplyBonus(Effective.Perception, Modifiers.Special.Perception);
		ApplyBonus(Effective.Endurance, Modifiers.Special.Endurance);
		ApplyBonus(Effective.Charisma, Modifiers.Special.Charisma);
		ApplyBonus(Effective.Intelligence, Modifiers.Special.Intelligence);
		ApplyBonus(Effective.Agility, Modifiers.Special.Agility);
		ApplyBonus(Effective.Luck, Modifiers.Special.Luck);
	}

	auto Result = GetDefault<UFOLDProgressionSettings>()->Evaluate(Sheet, Effective);
	for (const auto& Bonus : Modifiers.Skills)
	{
		if (auto* Rank = Result.Skills.Find(Bonus.Key))
			*Rank = static_cast<int32>(FMath::Clamp<int64>(int64(*Rank) + Bonus.Value, 0, Sheet.Advancement.SkillCap()));
	}
	return Result;
}

int32 UFOLDCharacterInstance::CreationBudget() const
{
	const auto* Type = Cast<UFOLDCharacterDefinition>(GetDefinition());
	return Type && !Snapshot.bCreated && !Progression.Experience && Progression.PerkRanks.IsEmpty()
		? Type->CreationBudget() : 0;
}

bool UFOLDCharacterInstance::FinalizeCreation(const FFOLDCharacterDraft& Candidate)
{
	if (!CreationBudget()) return false;
	const auto* Type = CastChecked<UFOLDCharacterDefinition>(GetDefinition());
	FFOLDProgression Draft;
	if (!Type->BuildPlayerProgression(Candidate, Draft)) return false;
	auto* ASC = FindLiveASC();
	if (ASC) Capture(*ASC);
	if (Snapshot.Health <= 0.f) return false;
	Progression = MoveTemp(Draft);
	Snapshot.Individual = Candidate.Personal;
	Snapshot.Individual.Identity.Name.TrimStartAndEndInline();
	Snapshot.bCreated = true;
	if (Type->bDeriveResources)
	{
		const auto Stats = EvaluateStats(nullptr);
		Snapshot.Health = FMath::Max(1.f, Snapshot.Health + Stats.StartingHealth - Snapshot.MaxHealth);
		Snapshot.MaxHealth = Stats.StartingHealth;
		// A full template is not a partially spent turn. Never refill a character who already acted.
		const bool bFull = Snapshot.ActionPoints == Snapshot.MaxActionPoints;
		Snapshot.MaxActionPoints = Stats.ActionPoints;
		Snapshot.ActionPoints = bFull ? Snapshot.MaxActionPoints : FMath::Min(Snapshot.ActionPoints, Snapshot.MaxActionPoints);
	}
	if (ASC) Apply(*ASC);
	if (auto* Actor = GetRepresentation())
		if (auto* Visuals = Actor->FindComponentByClass<UFOLDActionPresentation>()) Visuals->Refresh();
	return true;
}

bool UFOLDCharacterInstance::GainExperience(int32 Amount)
{
	auto Updated = Progression;
	if (!Updated.GainExperience(Amount)) return false;
	CommitExperience(MoveTemp(Updated));
	return true;
}

void UFOLDCharacterInstance::CommitExperience(FFOLDProgression&& Updated)
{
	const int32 Gained = Updated.Level() - Progression.Level();
	Progression = MoveTemp(Updated);
	if (Gained <= 0) return;

	const float Growth = Gained * Progression.Advancement.HealthPerLevel(Progression.Attributes.Endurance);
	auto* ASC = FindLiveASC();
	if (ASC && ASC->GetSet<UFOLDHealthSet>())
	{
		ASC->ApplyModToAttribute(UFOLDHealthSet::GetMaxHealthAttribute(), EGameplayModOp::Additive, Growth);
		if (IsValid(ASC) && ASC->GetNumericAttributeBase(UFOLDHealthSet::GetCurrentHealthAttribute()) > 0.f)
			ASC->ApplyModToAttribute(UFOLDHealthSet::GetCurrentHealthAttribute(), EGameplayModOp::Additive, Growth);
		if (IsValid(ASC)) Capture(*ASC);
	}
	else
	{
		Snapshot.MaxHealth += Growth;
		if (Snapshot.Health > 0.f) Snapshot.Health += Growth;
	}
}

bool UFOLDCharacterInstance::CanLearnPerk(FGameplayTag Perk) const
{
	const auto* Type = Cast<UFOLDCharacterDefinition>(GetDefinition());
	const auto* Rule = Type && Type->PerkCatalog ? Type->PerkCatalog->Perks.Find(Perk) : nullptr;
	if (!Rule || !Perk.IsValid() || Progression.AvailablePerks() <= 0
		|| Progression.Level() < Rule->MinimumLevel || Progression.PerkRanks.FindRef(Perk) >= Rule->RankLimit)
		return false;

	FFOLDRuleScope Scope(this);
	return Rule->Requirements.IsConfigured() && Scope.Meets(Rule->Requirements);
}

bool UFOLDCharacterInstance::LearnPerk(FGameplayTag Perk)
{
	if (!CanLearnPerk(Perk)) return false;
	const auto* Type = CastChecked<UFOLDCharacterDefinition>(GetDefinition());
	const auto& Rule = Type->PerkCatalog->Perks.FindChecked(Perk);
	const int32 PreviousPoints = EvaluateStats(nullptr).ActionPoints;
	if (!Progression.AddPerkRank(Perk, Rule.RankLimit)) return false;

	const auto Permanent = EvaluateStats(nullptr);
	auto* ASC = FindLiveASC();
	if (ASC) UFOLDSpecialSet::ApplyBase(*ASC, Permanent.Attributes);
	if (Type->bDeriveResources && PreviousPoints != Permanent.ActionPoints)
	{
		const float Delta = Permanent.ActionPoints - PreviousPoints;
		if (IsValid(ASC) && ASC->GetSet<UFOLDActionPointSet>())
		{
			ASC->ApplyModToAttribute(UFOLDActionPointSet::GetMaxPointsAttribute(), EGameplayModOp::Additive, Delta);
			if (IsValid(ASC)) Capture(*ASC);
		}
		else
		{
			Snapshot.MaxActionPoints = FMath::Max(0.f, Snapshot.MaxActionPoints + Delta);
			Snapshot.ActionPoints = FMath::Min(Snapshot.ActionPoints, Snapshot.MaxActionPoints);
		}
	}
	return true;
}
