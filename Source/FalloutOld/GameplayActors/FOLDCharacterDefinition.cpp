#include "GameplayActors/FOLDCharacterDefinition.h"

#include "Character/FOLDCharacterBody.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Character/FOLDPerkCatalog.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const UFOLDCharacterBodyFragment* UFOLDCharacterDefinition::GetBody() const
{
	return Cast<UFOLDCharacterBodyFragment>(FindFragment(UFOLDCharacterBodyFragment::StaticClass()));
}

bool UFOLDCharacterDefinition::BuildProgression(FFOLDProgression& OutProgression) const
{
	FFOLDProgression Initial;
	Initial.Attributes = Attributes;
	Initial.TaggedSkills = TaggedSkills;
	if (!InitializeProgression(Initial)) return false;
	OutProgression = MoveTemp(Initial);
	return true;
}

bool UFOLDCharacterDefinition::BuildPlayerProgression(const FFOLDAttributes& Allocation,
	const FGameplayTagContainer& ChosenSkills, FFOLDProgression& OutProgression) const
{
	if (!Allocation.IsValid() || Allocation.Total() != CreationBudget) return false;
	FFOLDProgression Initial;
	Initial.Attributes = Allocation;
	Initial.TaggedSkills = ChosenSkills;
	if (!InitializeProgression(Initial)) return false;
	OutProgression = MoveTemp(Initial);
	return true;
}

bool UFOLDCharacterDefinition::InitializeProgression(FFOLDProgression& Initial) const
{
	if (CreationBudget != 0 && !FMath::IsWithinInclusive(CreationBudget, 7, 70)) return false;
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
