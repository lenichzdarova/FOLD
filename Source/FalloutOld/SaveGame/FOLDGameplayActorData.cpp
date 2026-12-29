#include "SaveGame/FOLDGameplayActorData.h"

#include "Character/FOLDCharacterFeatures.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayActors/FOLDIdentityComponent.h"

bool FFOLDGameplayActorData::IsRestorable() const
{
	if (!ActorSubtype || ActorSubtype->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated)
		|| !Transform.IsValid() || SerializedData.IsEmpty()) return false;

	TSet<FName> Names;
	int32 IdentityCount = 0;
	for (const auto& Component : Components)
	{
		if (!Component.ComponentSubtype || Component.ComponentSubtype->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated)
			|| Component.ComponentSubtype->IsChildOf(UFOLDCharacterFeatureComponent::StaticClass())
			|| Component.ComponentName.IsNone() || Names.Contains(Component.ComponentName)
			|| Component.SerializedData.IsEmpty()) return false;

		Names.Add(Component.ComponentName);
		if (Component.ComponentSubtype->IsChildOf(UFOLDIdentityComponent::StaticClass())) ++IdentityCount;
	}
	return IdentityCount == 1;
}
