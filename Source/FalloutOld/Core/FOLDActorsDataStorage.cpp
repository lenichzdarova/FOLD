#include "Core/FOLDActorsDataStorage.h"

#include "Character/FOLDCharacterFeatures.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "SaveGame/Serializer.h"
#include "Entities/FOLDEntityProvider.h"
#include "Entities/FOLDEntity.h"

bool UFOLDActorsDataStorage::StoreActors(const TMap<FGuid, TWeakObjectPtr<AActor>>& Actors)
{
	TMap<FGuid, FFOLDGameplayActorData> Staged;
	Staged.Reserve(Actors.Num());
	for (const auto& Entry : Actors)
	{
		AActor* Actor = Entry.Value.Get();
		const auto* Identity = Actor ? Actor->FindComponentByClass<UFOLDIdentityComponent>() : nullptr;
		if (!Identity || !Entry.Key.IsValid() || Identity->GetID() != Entry.Key) return false;

		if (Actor->Implements<UFOLDEntityProvider>())
		{
			const auto* Instance = IFOLDEntityProvider::Find(Actor);
			if (!Instance || Instance->GetInstanceID() != Entry.Key || Instance->GetRepresentation() != Actor) return false;
		}
		if (auto* Character = Cast<AFOLDCharacter>(Actor)) Character->CharacterExtension->CaptureState();
		if (!IsValid(Actor) || Actor->IsActorBeingDestroyed()) return false;
		auto& Data = Staged.Add(Entry.Key);
		Data.Transform = Actor->GetActorTransform();
		Data.ActorSubtype = Actor->GetClass();
		if (!Serializer::SerializeObject(Actor, Data.SerializedData) || !IsValid(Actor)) return false;
		// Component serialization can remove other components.
		const auto* Visuals = Actor->FindComponentByClass<UFOLDActionPresentation>();
		TInlineComponentArray<UActorComponent*> Components(Actor);
		for (UActorComponent* Component : Components)
		{
			if (!IsValid(Component) || Component->GetOwner() != Actor) return false;
			if (Component->IsA<UFOLDCharacterFeatureComponent>() || (Visuals && Visuals->OwnsVisual(Component))) continue;
			auto& Record = Data.Components.AddDefaulted_GetRef();
			Record.ComponentSubtype = Component->GetClass();
			Record.ComponentName = Component->GetFName();
			Record.bRuntimeComponent = Component->CreationMethod == EComponentCreationMethod::Instance;
			if (!Serializer::SerializeObject(Component, Record.SerializedData) || !IsValid(Component)
				|| !IsValid(Actor) || Actor->IsActorBeingDestroyed()) return false;
		}
		if (!Data.IsRestorable()) return false;
	}
	// Keep the previous snapshot intact if any actor or component failed.
	ActorsSerializedData.Append(MoveTemp(Staged));
	return true;
}

bool UFOLDActorsDataStorage::ContainsActorData(FGuid ID) const
{
	return ActorsSerializedData.Contains(ID);
}

FFOLDGameplayActorData UFOLDActorsDataStorage::GetActorData(FGuid ID) const
{
	return ActorsSerializedData.FindRef(ID);
}
