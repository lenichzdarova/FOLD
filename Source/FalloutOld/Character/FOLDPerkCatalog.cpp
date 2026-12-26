#include "Character/FOLDPerkCatalog.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

FFOLDStatModifiers UFOLDPerkCatalog::Collect(const FGameplayTagContainer& TraitTags, const FFOLDProgression& Sheet) const
{
	FFOLDStatModifiers Total;
	auto Add = [&Total](const FFOLDStatModifiers& Modifier, int32 Ranks)
	{
		auto Accumulate = [Ranks](int32& Target, int32 Amount)
		{
			Target = static_cast<int32>(FMath::Clamp<int64>(Target + int64(Amount) * Ranks, MIN_int32, MAX_int32));
		};
		Accumulate(Total.Special.Strength, Modifier.Special.Strength);
		Accumulate(Total.Special.Perception, Modifier.Special.Perception);
		Accumulate(Total.Special.Endurance, Modifier.Special.Endurance);
		Accumulate(Total.Special.Charisma, Modifier.Special.Charisma);
		Accumulate(Total.Special.Intelligence, Modifier.Special.Intelligence);
		Accumulate(Total.Special.Agility, Modifier.Special.Agility);
		Accumulate(Total.Special.Luck, Modifier.Special.Luck);
		for (const auto& Skill : Modifier.Skills) Accumulate(Total.Skills.FindOrAdd(Skill.Key), Skill.Value);
	};

	for (const auto& Tag : TraitTags)
	{
		if (const auto* Modifier = Traits.Find(Tag)) Add(*Modifier, 1);
	}
	for (const auto& Rank : Sheet.PerkRanks)
	{
		if (const auto* Rule = Perks.Find(Rank.Key)) Add(Rule->PerRank, Rank.Value);
	}
	return Total;
}

bool UFOLDPerkCatalog::ValidateConfiguration(FString& Error) const
{
	Error.Reset();
	auto ValidSkills = [](const FFOLDStatModifiers& Modifier)
	{
		const auto& Skills = GetDefault<UFOLDProgressionSettings>()->Skills;
		for (const auto& Pair : Modifier.Skills)
		{
			if (!Pair.Key.IsValid() || !Skills.ContainsByPredicate([&Pair](const FFOLDSkillFormula& Formula)
			{
				return Formula.Skill == Pair.Key;
			})) return false;
		}
		return true;
	};
	for (const auto& Entry : Perks)
	{
		const auto& Rule = Entry.Value;
		if (!Entry.Key.IsValid() || Rule.MinimumLevel < 1 || Rule.RankLimit < 1
			|| !Rule.Requirements.IsConfigured() || !ValidSkills(Rule.PerRank))
		{
			Error = FString::Printf(TEXT("Invalid perk requirements or modifiers for %s"), *Entry.Key.ToString());
			return false;
		}
	}
	for (const auto& Entry : Traits)
	{
		if (!Entry.Key.IsValid() || !ValidSkills(Entry.Value))
		{
			Error = FString::Printf(TEXT("Invalid trait or skill modifier for %s"), *Entry.Key.ToString());
			return false;
		}
	}
	return true;
}

#if WITH_EDITOR
EDataValidationResult UFOLDPerkCatalog::IsDataValid(FDataValidationContext& Context) const
{
	const auto Result = Super::IsDataValid(Context);
	FString Error;
	if (!ValidateConfiguration(Error))
	{
		Context.AddError(FText::FromString(Error));
		return EDataValidationResult::Invalid;
	}
	return CombineDataValidationResults(Result, EDataValidationResult::Valid);
}
#endif
