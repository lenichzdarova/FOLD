#include "GameplayActors/FOLDCharacterDefinition.h"

#include "Character/FOLDCharacterBody.h"
#include "Character/FOLDCharacterCreation.h"
#include "Character/FOLDAppearanceCatalog.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Character/FOLDPerkCatalog.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const UFOLDCharacterBodyFragment* UFOLDCharacterDefinition::GetBody() const
{
	return Cast<UFOLDCharacterBodyFragment>(FindFragment(UFOLDCharacterBodyFragment::StaticClass()));
}

bool UFOLDCharacterDefinition::BuildProgression(FFOLDProgression& OutProgression, const FFOLDCharacterDraft* Overrides) const
{
	FFOLDProgression Initial;
	Initial.Attributes = Overrides ? Overrides->Attributes : Attributes;
	Initial.TaggedSkills = Overrides ? Overrides->TaggedSkills : TaggedSkills;
	if (!InitializeProgression(Initial)) return false;
	OutProgression = MoveTemp(Initial);
	return true;
}

FFOLDCharacterDraft UFOLDCharacterDefinition::NewDraft() const
{
	FFOLDCharacterDraft Draft;
	if (Creation) Draft.Personal.Identity = Creation->Initial;
	Draft.Personal.bOverrideTraits = true;
	if (Looks) Draft.Personal.Appearance = Looks->Initial;
	return Draft;
}

bool FFOLDIndividual::IsValid() const
{
	// RPG creation limits are stricter than these checks on inherited or authored records.
	if (Identity.Age < 0 || Identity.Name.Len() > 1024 || Identity.Name != Identity.Name.TrimStartAndEnd()
		|| Identity.Name.GetCharArray().ContainsByPredicate([](TCHAR Ch){ return Ch && Ch < 32; })
		|| (!bOverrideTraits && !Traits.IsEmpty())) return false;
	for (auto Tag : Traits) if (!Tag.IsValid()) return false;
	return true;
}

FString FOLDCharacterCreation::CheckPlayer(const UFOLDCharacterDefinition& Type, const FFOLDIndividual& Person)
{
	const auto* Creation = Type.Creation.Get();
	const auto* PerkCatalog = Type.PerkCatalog.Get();
	if (!Creation) return TEXT("Для этого персонажа создание недоступно");
	const auto& Who = Person.Identity;
	const FString CleanName = Who.Name.TrimStartAndEnd();
	if (CleanName.IsEmpty() || CleanName.Len() > Creation->NameLimit || CleanName.GetCharArray().ContainsByPredicate([](TCHAR Ch){ return Ch && Ch < 32; }))
		return FString::Printf(TEXT("Введите имя от 1 до %d знаков"), Creation->NameLimit);
	if (!FMath::IsWithinInclusive(Who.Age, Creation->MinimumAge, Creation->MaximumAge))
		return FString::Printf(TEXT("Возраст от %d до %d лет"), Creation->MinimumAge, Creation->MaximumAge);
	if (!Creation->Genders.Contains(Who.Gender)) return TEXT("Выберите пол");
	if (!Person.bOverrideTraits || Person.Traits.Num() > 2) return TEXT("Можно выбрать до двух особенностей");
	for (const auto& Tag : Person.Traits)
	{
		const auto* Card = Creation->Card(Tag);
		if (!Card || !PerkCatalog || !PerkCatalog->Traits.Contains(Tag)) return TEXT("Неизвестная особенность");
		if (Person.Traits.HasAnyExact(Card->Conflicts))
			return TEXT("Несовместимые особенности. Снимите отметку с «") + Card->Title.ToString() + TEXT("»");
	}
	return {};
}

FString UFOLDCharacterDefinition::CheckDraft(const FFOLDCharacterDraft& Draft, FFOLDProgression& OutProgression, bool bFinal) const
{
	const auto& Person = Draft.Personal;
	const auto Problem = FOLDCharacterCreation::CheckPlayer(*this,Person);
	if (!Problem.IsEmpty()) return Problem;
	auto Look = Person.Appearance;
	if (Looks && !Looks->Normalize(Look)) return TEXT("Проверьте совместимость облика");
	if (!Draft.Attributes.IsValid() || Draft.Attributes.Total() > Creation->Budget) return TEXT("Превышен бюджет SPECIAL");
	if (bFinal && Draft.Attributes.Total() != Creation->Budget) return TEXT("Распределите оставшиеся очки SPECIAL");
	if (Draft.TaggedSkills.Num() > 3 || (bFinal && Draft.TaggedSkills.Num() != 3))
		return TEXT("Выберите ровно три ключевых навыка");
	if (!BuildProgression(OutProgression, &Draft)) return TEXT("Проверьте начальные навыки");
	return {};
}

bool UFOLDCharacterDefinition::InitializeProgression(FFOLDProgression& Initial) const
{
	if (Creation && !FMath::IsWithinInclusive(CreationBudget(), 7, 70)) return false;
	if (!GetDefault<UFOLDProgressionSettings>()->Initialize(Initial)) return false;
	for (const auto& Rank : StartingRanks)
	{
		if (!Initial.Skills.Contains(Rank.Key)) return false;
		Initial.Skills.Add(Rank.Key, Rank.Value);
	}
	Initial.StartingSkills = Initial.Skills;
	FString Error;
	if (PerkCatalog && !PerkCatalog->ValidateConfiguration(Error)) return false;
	return Initial.IsValid();
}

#if WITH_EDITOR
EDataValidationResult UFOLDCharacterDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const auto Result = Super::IsDataValid(Context);
	FString Error;
	if (!UFOLDCharacterFeaturesFragment::Validate(this, Error))
	{
		Context.AddError(FText::FromString(GetPathName() + TEXT(" — ") + Error));
		return EDataValidationResult::Invalid;
	}
	bool bHasBody = false;
	for (const auto& Fragment : Fragments)
	{
		const auto* Body = Cast<UFOLDCharacterBodyFragment>(Fragment);
		if (!Body) continue;
		if (bHasBody || !Body->HasValidGeometry())
		{
			Context.AddError(FText::Format(NSLOCTEXT("FOLD", "InvalidCharacterBody",
				"{0} accepts one optional body with finite transforms and 0 < radius <= half height."), FText::FromString(GetPathName())));
			return EDataValidationResult::Invalid;
		}
		bHasBody = true;
	}
	FFOLDProgression Initial;
	if (!BuildProgression(Initial))
	{
		Context.AddError(FText::Format(NSLOCTEXT("FOLD", "InvalidCharacterProgression",
			"{0} has invalid SPECIAL, creation budget, skill ranks or progression settings."), FText::FromString(GetPathName())));
		return EDataValidationResult::Invalid;
	}
	return CombineDataValidationResults(Result, EDataValidationResult::Valid);
}
#endif
