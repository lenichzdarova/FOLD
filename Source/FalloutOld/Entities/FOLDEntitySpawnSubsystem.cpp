#include "Entities/FOLDEntitySpawnSubsystem.h"

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Engine/World.h"
#include "CollisionShape.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Items/FOLDItemFragments.h"
#include "Mechanics/Interaction/FOLDInteraction.h"
#include "NavigationSystem.h"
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
	if (From && (!IsValid(From) || !From->Inventory->CanUse(Item))) return nullptr;
	TGuardValue<bool> Guard(Item->bTransferring, true);
	int32 PreviousIndex = INDEX_NONE;
	if (From)
	{
		if (!Item->GetTypedOuter<UFOLDEntitySubsystem>()->Owns(From)) return nullptr;
		PreviousIndex = From->Inventory->Detach(*Item);
		Item->DroppedBy = From->GetInstanceID();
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
	if (From)
	{
		Item->DroppedBy.Invalidate();
		From->Inventory->Attach(*Item, PreviousIndex);
	}
	return nullptr;
}

bool UFOLDEntitySpawnSubsystem::CanPickUpItem(AFOLDItemActor* Source, UFOLDCharacterInstance* Recipient) const
{
	if (!IsValid(Source) || Source->GetWorld() != GetWorld() || Source->IsActorBeingDestroyed()
		|| Source->IsActorBeginningPlay() || !IsValid(Recipient)) return false;
	auto* Item = Source->GetItem();
	if (Recipient->Inventory->bUpdating || !Recipient->Inventory->CanAccept(Item) || Item->GetRepresentation() != Source) return false;
	const auto* Definition = CastChecked<UFOLDItemDefinition>(Item->GetDefinition());
	auto Scope = FFOLDRuleScope::ForTarget(Recipient, Source);
	return Definition->Allows(EFOLDItemOperation::PickUp, Scope);
}

bool UFOLDEntitySpawnSubsystem::PickUpItem(AFOLDItemActor* Source, UFOLDCharacterInstance* Recipient)
{
	const auto* Stack = IsValid(Source) ? Source->GetItem() : nullptr;
	return Stack && TakeUnits(Source, Recipient, Stack->GetQuantity(), Stack->GetQuantity());
}

bool UFOLDEntitySpawnSubsystem::TakeUnits(AFOLDItemActor* Source, UFOLDCharacterInstance* Recipient, int32 Count, int32 Observed)
{
	if (!CanPickUpItem(Source, Recipient)) return false;
	auto* Item = Source->GetItem();
	if (!Item || !FFOLDStackAmount{Count,Observed}.Matches(Item->Quantity)) return false;
	if (!Recipient->Inventory->Adding(Cast<UFOLDItemDefinition>(Item->GetDefinition()), Count, Item->Rounds).Allowed()) return false;
	TGuardValue<bool> Guard(Item->bTransferring, true);
	if (Count < Observed)
	{
		if (Item->Rounds || Item->Fragment<UFOLDWeaponFragment>()) return false;
		auto* Registry = Item->GetTypedOuter<UFOLDEntitySubsystem>();
		auto* Part = Registry->CreateItem(CastChecked<UFOLDItemDefinition>(Item->GetDefinition()), Count);
		if (!Part) return false;
		Item->Quantity -= Count;
		Recipient->Inventory->Attach(*Part);
		return true;
	}
	TGuardValue<bool> Update(Recipient->Inventory->bUpdating, true);
	if (!Source->Destroy()) return false;
	Item->GroundMap = NAME_None;
	Item->DroppedBy.Invalidate();
	Recipient->Inventory->Attach(*Item);
	return true;
}

bool UFOLDEntitySpawnSubsystem::FindDropPoint(AFOLDCharacter& Actor, FVector& Out) const
{
	auto* World = GetWorld();
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!Nav || Actor.GetWorld() != World) return false;
	const auto Feet = Actor.GetNavAgentLocation();
	const FCollisionQueryParams Trace(SCENE_QUERY_STAT(FOLDDrop), false, &Actor);
	const auto Probe = FCollisionShape::MakeBox(FVector(21,16,10));
	for (float Distance : {85.f,115.f})
	{
		for (int32 I=0; I<12; ++I)
		{
			const auto Candidate = Feet + Actor.GetActorForwardVector().RotateAngleAxis(I*30.f, FVector::UpVector)*Distance;
			FNavLocation Projected;
			if (!Nav->ProjectPointToNavigation(Candidate, Projected, FVector(15,15,35))) continue;
			FHitResult Floor;
			const auto Lift = FVector(0,0,38);
			if (!World->LineTraceSingleByChannel(Floor,Projected.Location+Lift,Projected.Location-Lift,ECC_Visibility,Trace)
				|| Floor.ImpactNormal.Z < .9f || !Floor.GetComponent() || !Floor.GetComponent()->IsCollisionEnabled()
				|| Floor.GetComponent()->GetCollisionObjectType()!=ECC_WorldStatic) continue;
			const FVector Point = Floor.ImpactPoint + FVector(0,0,12);
			if (FVector::DistSquared(Actor.GetActorLocation(),Point)>FMath::Square(155.f)
				|| World->LineTraceTestByChannel(Actor.GetActorLocation(),Point,ECC_Visibility,Trace)
				|| World->OverlapBlockingTestByChannel(Point,FQuat::Identity,ECC_Visibility,Probe,Trace)
				|| World->OverlapBlockingTestByChannel(Point,FQuat::Identity,ECC_Pawn,Probe,Trace)) continue;
			Out = Point;
			return true;
		}
	}
	return false;
}

bool UFOLDEntitySpawnSubsystem::CanDrop(AFOLDCharacter& Actor, UFOLDItemInstance* Stack,
	int32 Count, int32 Observed, FVector& Out) const
{
	auto* User = Actor.CharacterExtension->GetCharacterInstance();
	if (!User || Actor.Health->bDead || !User->Inventory->CanUse(Stack)
		|| !FFOLDStackAmount{Count,Observed}.Matches(Stack->GetQuantity())
		|| (Count<Observed && !User->Inventory->CanSplit(Stack))) return false;
	const auto* Type = CastChecked<UFOLDItemDefinition>(Stack->GetDefinition());
	FFOLDRuleScope Scope(User);
	return !Type->bProtectedCargo && Type->Allows(EFOLDItemOperation::Exchange, Scope)
		&& Type->Allows(EFOLDItemOperation::PickUp, Scope) && FindDropPoint(Actor, Out);
}

bool UFOLDEntitySpawnSubsystem::Drop(AFOLDCharacter& Actor, UFOLDItemInstance* Stack, int32 Count, int32 Observed)
{
	FVector Point;
	if (!CanDrop(Actor,Stack,Count,Observed,Point)) return false;
	auto* User = Actor.CharacterExtension->GetCharacterInstance();
	auto& Bag = *User->Inventory;
	auto* Part = Count == Observed ? Stack : Bag.Split(Stack, Count);
	if (!Part) return false;
	auto* Ground = SpawnItem(Part, FTransform(Point), User);
	if (Ground && Ground->DisplayMesh->GetStaticMesh() && Ground->GetItem() == Part
		&& CanPickUpItem(Ground,User)
		&& FOLDInteraction::InReachFrom(&Actor,Ground,Actor.GetActorLocation(),FFOLDInteractionOption().Range)) return true;
	if (Ground)
	{
		if (!Ground->Destroy()) return false;
		Part->DroppedBy.Invalidate();
		Bag.Attach(*Part);
	}
	if (Part != Stack) verify(Bag.Merge(Stack, Part));
	return false;
}
