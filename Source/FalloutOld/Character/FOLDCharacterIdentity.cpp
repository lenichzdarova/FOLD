#include "Character/FOLDCharacterIdentity.h"

FFOLDCharacterAppearance FFOLDCharacterAppearance::WithDefaults(const FFOLDCharacterAppearance& Defaults) const
{
	auto Result = *this;
	if (Body.IsNone()) Result.Body = Defaults.Body;
	if (Head.IsNone()) Result.Head = Defaults.Head;
	if (Hair.IsNone()) Result.Hair = Defaults.Hair;
	if (HairColor.IsNone()) Result.HairColor = Defaults.HairColor;
	if (Beard.IsNone()) Result.Beard = Defaults.Beard;
	if (Skin.IsNone()) Result.Skin = Defaults.Skin;
	if (Portrait.IsNone()) Result.Portrait = Defaults.Portrait;
	return Result;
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
