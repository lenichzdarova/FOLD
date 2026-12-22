#include "Core/FOLDActorRefSubsystem.h"
#include "Engine/World.h"

void UFOLDActorRefSubsystem::RegisterActor(AActor* Actor, const FGameplayTag& Tag, const FGuid& Guid)
{
	if (Tag.IsValid())
	{
		ActorRefs.Add(Tag, Actor);
		ActorGuids.Add(Tag, Guid);
	}
}

void UFOLDActorRefSubsystem::UnregisterActor(const FGameplayTag& Tag)
{
	ActorRefs.Remove(Tag);
	ActorGuids.Remove(Tag);
}

AActor* UFOLDActorRefSubsystem::GetActorByTag(FGameplayTag ActorTag)
{
	if (!ActorRefs.Contains(ActorTag)) return nullptr;
	return ActorRefs.Find(ActorTag)->Get();
}

AActor* UFOLDActorRefSubsystem::GetActorByTagStatic(const UObject* WorldContext, FGameplayTag ActorTag)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	auto* Registry = World ? World->GetSubsystem<UFOLDActorRefSubsystem>() : nullptr;
	return Registry ? Registry->GetActorByTag(ActorTag) : nullptr;
}

const FGuid& UFOLDActorRefSubsystem::GetActorGuid(FGameplayTag ActorTag)
{
	static const FGuid Invalid;
	const FGuid* Found = ActorGuids.Find(ActorTag);
	return Found ? *Found : Invalid;
}
