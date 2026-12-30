#pragma once

#include "Rules/FOLDAttributes.h"

namespace FOLDRetro
{
	struct FFOLDSpecialRow
	{
		const TCHAR* Title;
		const TCHAR* Art;
		int32 FFOLDAttributes::* Value;
	};
	inline const FFOLDSpecialRow Attributes[] = {
		{TEXT("Сила"),TEXT("Strength"),&FFOLDAttributes::Strength},
		{TEXT("Восприятие"),TEXT("Perception"),&FFOLDAttributes::Perception},
		{TEXT("Выносливость"),TEXT("Endurance"),&FFOLDAttributes::Endurance},
		{TEXT("Харизма"),TEXT("Charisma"),&FFOLDAttributes::Charisma},
		{TEXT("Интеллект"),TEXT("Intellect"),&FFOLDAttributes::Intelligence},
		{TEXT("Ловкость"),TEXT("Agility"),&FFOLDAttributes::Agility},
		{TEXT("Удача"),TEXT("Luck"),&FFOLDAttributes::Luck}
	};
}
