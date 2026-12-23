#include "Rules/FOLDConsequence.h"

bool FFOLDConsequence::IsValid() const
{
	return !Add.HasAnyExact(Remove) && (ReputationDelta == 0 || Faction.IsValid());
}
