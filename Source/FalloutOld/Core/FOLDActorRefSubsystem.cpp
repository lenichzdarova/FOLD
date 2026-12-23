#include "Core/FOLDActorRefSubsystem.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayActors/FOLDIdentityComponent.h"

const UFOLDIdentityComponent* UFOLDActorRefSubsystem::FindIdentity(FGameplayTag ActorTag) const
{
	const auto* Identity = ActorRefs.FindRef(ActorTag).Get();
	AActor* Actor = Identity ? Identity->GetOwner() : nullptr;
	return IsValid(Actor) && !Actor->IsActorBeingDestroyed() ? Identity : nullptr;
}

bool UFOLDActorRefSubsystem::RegisterActor(UFOLDIdentityComponent& Identity)
{
	const FGameplayTag Tag = Identity.GetTag();
	if (!Tag.IsValid() || !Identity.GetID().IsValid() || Identity.GetWorld() != GetWorld()) return false;
	if (const auto* Current = FindIdentity(Tag)) return Current == &Identity;
	ActorRefs.Add(Tag, &Identity);
	return true;
}

void UFOLDActorRefSubsystem::UnregisterActor(const UFOLDIdentityComponent& Identity)
{
	const auto* Current = ActorRefs.Find(Identity.GetTag());
	if (Current && Current->Get() == &Identity) ActorRefs.Remove(Identity.GetTag());
}

AActor* UFOLDActorRefSubsystem::GetActorByTag(FGameplayTag ActorTag) const
{
	const auto* Identity = FindIdentity(ActorTag);
	return Identity ? Identity->GetOwner() : nullptr;
}

AActor* UFOLDActorRefSubsystem::GetActorByTagStatic(const UObject* WorldContext, FGameplayTag ActorTag)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	auto* Registry = World ? World->GetSubsystem<UFOLDActorRefSubsystem>() : nullptr;
	return Registry ? Registry->GetActorByTag(ActorTag) : nullptr;
}

FGuid UFOLDActorRefSubsystem::GetActorGuid(FGameplayTag ActorTag) const
{
	const auto* Identity = FindIdentity(ActorTag);
	return Identity ? Identity->GetID() : FGuid();
}
