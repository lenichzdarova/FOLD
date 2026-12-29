#include "GameplayActors/FOLDCharacterDefinition.h"

#include "Character/FOLDCharacterBody.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Character/FOLDPerkCatalog.h"
#include "Mechanics/Attributes/AttributeListConfig.h"
#include "Mechanics/Skills/SkillListConfig.h"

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
	const auto* Source = Cast<UFOLDStartingStatsFragment>(FindFragment(UFOLDStartingStatsFragment::StaticClass()));
	if (Source && Source->Attributes)
	{
		// The prototype initializes unspecified values to zero. Keep the definition's fallback for them.
		auto Import = [Source](FName AttributeName, int32& Attribute)
		{
			const auto Tag = FGameplayTag::RequestGameplayTag(AttributeName, false);
			const int32 Value = Source->Attributes->Attributes.FindRef(Tag);
			if (Value != 0) Attribute = Value;
		};
		Import(TEXT("Character.Attributes.Strength"), Initial.Attributes.Strength);
		Import(TEXT("Character.Attributes.Perception"), Initial.Attributes.Perception);
		Import(TEXT("Character.Attributes.Endurance"), Initial.Attributes.Endurance);
		Import(TEXT("Character.Attributes.Charisma"), Initial.Attributes.Charisma);
		Import(TEXT("Character.Attributes.Intelligence"), Initial.Attributes.Intelligence);
		Import(TEXT("Character.Attributes.Agility"), Initial.Attributes.Agility);
		Import(TEXT("Character.Attributes.Luck"), Initial.Attributes.Luck);
	}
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
	const auto* Source = Cast<UFOLDStartingStatsFragment>(FindFragment(UFOLDStartingStatsFragment::StaticClass()));
	if (!GetDefault<UFOLDProgressionSettings>()->Initialize(Initial)) return false;
	if (Source && Source->Skills)
	{
		for (const auto& Entry : Source->Skills->Skills)
		{
			if (!Entry.Value.bAllowed || Entry.Value.SkillLevel == 0) continue;
			if (!Initial.Skills.Contains(Entry.Key)) return false;
			Initial.Skills.Add(Entry.Key, Entry.Value.SkillLevel);
		}
	}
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
