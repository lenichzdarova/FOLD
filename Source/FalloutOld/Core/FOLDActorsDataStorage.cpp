#include "Core/FOLDActorsDataStorage.h"
#include "Core/FOLDLog.h"

#include "GameplayActors/FOLDCharacter.h"
#include "Character/FOLDCharacterInstance.h"
#include "Engine/GameInstance.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "SaveGame/Serializer.h"
#include "Engine/World.h"

void UFOLDActorsDataStorage::StoreActor(AActor* Actor)
{
	const UFOLDIdentityComponent* Identity = IsValid(Actor) ? Actor->FindComponentByClass<UFOLDIdentityComponent>() : nullptr;
	if (!Identity || !Identity->GetID().IsValid()) return;

	if (auto* Character = Cast<AFOLDCharacter>(Actor)) Character->CharacterExtension->CaptureState();
	FFOLDGameplayActorData Data;
	Data.Transform = Actor->GetActorTransform();
	Data.ActorSubtype = Actor->GetClass();
	Serializer::SerializeObject(Actor, Data.SerializedData);
	for (UActorComponent* Component : Actor->GetComponents())
	{
		if (!IsValid(Component)) continue;
		auto& Record = Data.Components.AddDefaulted_GetRef();
		Record.ComponentSubtype = Component->GetClass();
		Record.ComponentName = Component->GetFName();
		Record.bRuntimeComponent = Component->CreationMethod == EComponentCreationMethod::Instance;
		Serializer::SerializeObject(Component, Record.SerializedData);
	}
	ActorsSerializedData.Add(Identity->GetID(), MoveTemp(Data));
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
	Serializer::DeserializeObject(Actor, Data.SerializedData);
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
			continue;
		}
		Restored.Add(Match);
		Serializer::DeserializeObject(Match, Record.SerializedData);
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
	if (auto* Character = Cast<AFOLDCharacter>(Actor))
	{
		if (auto* Registry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>())
		{
			if (auto* Instance = Registry->FindCharacter(ID)) Character->Template = Cast<UFOLDCharacterDefinition>(Instance->Definition.Get());
		}
	}
	Actor->FinishSpawning(Transform);
	if (!IsValid(Actor)) return nullptr;
	if (auto* Identity = Actor->FindComponentByClass<UFOLDIdentityComponent>())
	{
		Identity->SetID(ID);
		if (AActor* Restored = RestoreActor(Actor)) return Restored;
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
