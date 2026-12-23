#include "Rules/FOLDAttributes.h"

bool FFOLDAttributes::IsValid() const
{
	for (int32 Value : { Strength, Perception, Endurance, Charisma, Intelligence, Agility, Luck })
	{
		if (Value < 1 || Value > 10) return false;
	}
	return true;
}
