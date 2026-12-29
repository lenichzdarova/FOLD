#include "Entities/FOLDEntitySpawnSubsystem.h"

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Engine/World.h"
#include "Entities/FOLDEntityExtensionComponent.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "Rules/FOLDRuleScope.h"

namespace
{
	bool CanSpawnEntity(const UWorld& World, const UFOLDEntityInstance* Instance, const FTransform& Transform)
	{
		if (!IsValid(Instance) || Instance->GetRepresentation() || !Transform.IsValid()) return false;
		const auto* Registry = Instance->GetTypedOuter<UFOLDEntitySubsystem>();
		return Registry && Registry->Owns(Instance) && Registry->GetGameInstance() == World.GetGameInstance();
	}
}

AFOLDCharacter* UFOLDEntitySpawnSubsystem::SpawnCharacter(UFOLDCharacterInstance* Character,
	TSubclassOf<AFOLDCharacter> ActorClass, const FTransform& Transform)
{
	if (!ActorClass) ActorClass = AFOLDCharacter::StaticClass();
	if (!CanSpawnEntity(*GetWorld(), Character, Transform) || ActorClass->HasAnyClassFlags(CLASS_Abstract))
		return nullptr;

	auto* Actor = GetWorld()->SpawnActorDeferred<AFOLDCharacter>(ActorClass.Get(), Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
	if (!IsValid(Actor)) return nullptr;
	Actor->IDComponent->SetID(Character->GetInstanceID());
	Actor->Template = Cast<UFOLDCharacterDefinition>(Character->GetDefinition());
	if (!Actor->EntityExtension->Bind(Character) || !UFOLDCharacterFeaturesFragment::Install(*Actor))
	{
		Actor->Destroy();
		return nullptr;
	}
	Actor->FinishSpawning(Transform);
	if (!IsValid(Actor) || Actor->IsActorBeingDestroyed()) return nullptr;
	if (Actor->GetEntityInstance() == Character) return Actor;
	Actor->Destroy();
	return nullptr;
}

AFOLDItemActor* UFOLDEntitySpawnSubsystem::SpawnItem(UFOLDItemInstance* Item, const FTransform& Transform,
	UFOLDCharacterInstance* From)
{
	if (!CanSpawnEntity(*GetWorld(), Item, Transform) || !Item->GroundMap.IsNone() || Item->bTransferring) return nullptr;
	const auto* Definition = Cast<UFOLDItemDefinition>(Item->GetDefinition());
	if (!Definition) return nullptr;
	UClass* ClassToSpawn = Definition->WorldActorClass ? Definition->WorldActorClass.Get() : AFOLDItemActor::StaticClass();
	if (ClassToSpawn->HasAnyClassFlags(CLASS_Abstract)) return nullptr;

	// Construction scripts, BeginPlay and destruction callbacks may issue nested commands.
	if (From && (!IsValid(From) || !From->Inventory->CanRemove(Item))) return nullptr;
	TGuardValue<bool> Guard(Item->bTransferring, true);
	int32 PreviousIndex = INDEX_NONE;
	if (From)
	{
		if (!Item->GetTypedOuter<UFOLDEntitySubsystem>()->Owns(From)) return nullptr;
		PreviousIndex = From->Inventory->Detach(*Item);
		if (PreviousIndex == INDEX_NONE) return nullptr;
	}
	else if (Item->Holder.IsValid()) return nullptr;

	auto* Actor = GetWorld()->SpawnActorDeferred<AFOLDItemActor>(ClassToSpawn, Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
	if (IsValid(Actor) && Actor->AssignItem(Item))
	{
		Actor->FinishSpawning(Transform);
		if (IsValid(Actor) && !Actor->IsActorBeingDestroyed() && Actor->GetItem() == Item) return Actor;
	}

	if (IsValid(Actor)) Actor->Destroy();
	Item->GroundMap = NAME_None;
	if (From) From->Inventory->Attach(*Item, PreviousIndex);
	return nullptr;
}

bool UFOLDEntitySpawnSubsystem::CanPickUpItem(AFOLDItemActor* Source, UFOLDCharacterInstance* Recipient) const
{
	if (!IsValid(Source) || Source->GetWorld() != GetWorld() || Source->IsActorBeingDestroyed()
		|| Source->IsActorBeginningPlay() || !IsValid(Recipient)) return false;
	auto* Item = Source->GetItem();
	if (!Recipient->Inventory->CanAccept(Item) || Item->GetRepresentation() != Source) return false;
	const auto* Definition = CastChecked<UFOLDItemDefinition>(Item->GetDefinition());
	auto Scope = FFOLDRuleScope::ForTarget(Recipient, Source);
	return Definition->Allows(EFOLDItemOperation::PickUp, Scope);
}

bool UFOLDEntitySpawnSubsystem::PickUpItem(AFOLDItemActor* Source, UFOLDCharacterInstance* Recipient)
{
	if (!CanPickUpItem(Source, Recipient)) return false;
	auto* Item = Source->GetItem();

	TGuardValue<bool> Guard(Item->bTransferring, true);
	if (!Source->Destroy()) return false;
	Item->GroundMap = NAME_None;
	Recipient->Inventory->Attach(*Item);
	return true;
}
