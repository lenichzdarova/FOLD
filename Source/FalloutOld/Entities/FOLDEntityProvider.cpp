#include "Entities/FOLDEntityProvider.h"

UFOLDEntityInstance* IFOLDEntityProvider::Find(const UObject* Object)
{
	const auto* Provider = IsValid(Object) ? Cast<IFOLDEntityProvider>(Object) : nullptr;
	return Provider ? Provider->GetEntityInstance() : nullptr;
}
