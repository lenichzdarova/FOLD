#include "Core/FOLDActorsDataStorage.h"
#include "Core/FOLDLog.h"

#include "GameplayActors/FOLDCharacter.h"
#include "Character/FOLDCharacterInstance.h"
#include "Engine/GameInstance.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "SaveGame/Serializer.h"
#include "Items/FOLDItem.h"
#include "Entities/FOLDEntityProvider.h"
#include "Engine/World.h"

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
		auto& Data = Staged.Add(Entry.Key);
		Data.Transform = Actor->GetActorTransform();
		Data.ControlRotator = FRotator::ZeroRotator;
		Data.ActorSubtype = Actor->GetClass();
		if (!Serializer::SerializeObject(Actor, Data.SerializedData) || !IsValid(Actor)) return false;
		// Component serialization can remove other components.
		TInlineComponentArray<UActorComponent*> Components(Actor);
		for (UActorComponent* Component : Components)
		{
			if (!IsValid(Component)) return false;
			auto& Record = Data.Components.AddDefaulted_GetRef();
			Record.ComponentSubtype = Component->GetClass();
			Record.ComponentName = Component->GetFName();
			Record.bRuntimeComponent = Component->CreationMethod == EComponentCreationMethod::Instance;
			if (!Serializer::SerializeObject(Component, Record.SerializedData)) return false;
		}
	}
	// Keep the previous snapshot intact if any actor or component failed.
	ActorsSerializedData.Append(MoveTemp(Staged));
	return true;
}

AActor* UFOLDActorsDataStorage::RestoreActor(AActor* Actor)
{
	const UFOLDIdentityComponent* Identity = IsValid(Actor) ? Actor->FindComponentByClass<UFOLDIdentityComponent>() : nullptr;
	if (!Identity) return nullptr;

	const FGuid ID = Identity->GetID();
	const auto* Saved = ActorsSerializedData.Find(ID);
	if (!Saved || !Saved->ActorSubtype) return nullptr;
	if (Saved->ActorSubtype != Actor->GetClass())
	{
		AActor* Replacement = SpawnActorAndRestore(ID);
		if (IsValid(Replacement)) Actor->Destroy();
		return Replacement;
	}

	// Deserialization can run game code and mutate the subsystem.
	const FFOLDGameplayActorData Data = *Saved;
	Actor->SetActorTransform(Data.Transform);
	if (!Serializer::DeserializeObject(Actor, Data.SerializedData)) return nullptr;
	TSet<UActorComponent*> Restored;
	for (const auto& Record : Data.Components)
	{
		if (!Record.ComponentSubtype) continue;
		UActorComponent* Match = nullptr;
		for (UActorComponent* Candidate : Actor->GetComponents())
		{
			if (!IsValid(Candidate) || Candidate->GetClass() != Record.ComponentSubtype.Get()
				|| Restored.Contains(Candidate)) continue;
			if (!Record.ComponentName.IsNone() && Record.ComponentName != Candidate->GetFName()) continue;
			// Old records with no name can only be matched unambiguously by a unique class.
			if (Match)
			{
				Match = nullptr;
				break;
			}
			Match = Candidate;
		}

		if (!Match && Record.bRuntimeComponent && !Record.ComponentName.IsNone()
			&& !FindObjectFast<UObject>(Actor, Record.ComponentName)
			&& !Record.ComponentSubtype->HasAnyClassFlags(CLASS_Abstract))
		{
			Match = NewObject<UActorComponent>(Actor, Record.ComponentSubtype.Get(), Record.ComponentName);
			Actor->AddInstanceComponent(Match);
			Actor->FinishAddComponent(Match, false, FTransform::Identity);
		}
		if (!IsValid(Match))
		{
			UE_LOG(LogFOLDWorld, Warning, TEXT("Skipping unmatched component %s on %s"),
				*Record.ComponentName.ToString(), *ID.ToString());
			if (Record.bRuntimeComponent) return nullptr;
			continue;
		}
		Restored.Add(Match);
		if (!Serializer::DeserializeObject(Match, Record.SerializedData)) return nullptr;
	}
	return Actor;
}

AActor* UFOLDActorsDataStorage::SpawnActorAndRestore(FGuid ID)
{
	UWorld* World = GetWorld();
	const auto* Saved = ActorsSerializedData.Find(ID);
	if (!World || !Saved || !Saved->ActorSubtype || !ID.IsValid()) return nullptr;

	const FTransform Transform = Saved->Transform;
	AActor* Actor = World->SpawnActorDeferred<AActor>(Saved->ActorSubtype, Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!IsValid(Actor)) return nullptr;
	// Native components must see the saved identity before BeginPlay.
	if (auto* Identity = Actor->FindComponentByClass<UFOLDIdentityComponent>()) Identity->SetID(ID);
	if (auto* Registry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>())
	{
		if (auto* Character = Cast<AFOLDCharacter>(Actor))
		{
			if (auto* Instance = Registry->FindCharacter(ID))
				Character->Template = Cast<UFOLDCharacterDefinition>(Instance->GetDefinition());
		}
		else if (auto* ItemActor = Cast<AFOLDItemActor>(Actor))
		{
			if (auto* Item = Registry->FindItem(ID))
				ItemActor->ItemDefinition = Cast<UFOLDItemDefinition>(Item->GetDefinition());
		}
	}
	Actor->FinishSpawning(Transform);
	if (!IsValid(Actor)) return nullptr;
	if (auto* Identity = Actor->FindComponentByClass<UFOLDIdentityComponent>())
	{
		if (Identity->GetID() != ID && !Actor->HasActorBegunPlay()) Identity->SetID(ID);
		if (Identity->GetID() == ID)
		{
			if (AActor* Restored = RestoreActor(Actor)) return Restored;
		}
	}
	if (IsValid(Actor)) Actor->Destroy();
	return nullptr;
}

bool UFOLDActorsDataStorage::ContainsActorData(FGuid ID) const
{
	return ActorsSerializedData.Contains(ID);
}

FFOLDGameplayActorData UFOLDActorsDataStorage::GetActorData(FGuid ID) const
{
	return ActorsSerializedData.FindRef(ID);
}
