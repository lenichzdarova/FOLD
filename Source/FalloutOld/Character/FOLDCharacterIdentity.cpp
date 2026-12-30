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
