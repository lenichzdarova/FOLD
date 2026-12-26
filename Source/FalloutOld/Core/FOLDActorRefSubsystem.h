#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "FOLDActorRefSubsystem.generated.h"

class UFOLDIdentityComponent;

// Named world roles only. GUID and owner always come from the same live identity.
UCLASS()
class FALLOUTOLD_API UFOLDActorRefSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	bool RegisterActor(UFOLDIdentityComponent& Identity);
	void UnregisterActor(const UFOLDIdentityComponent& Identity);

	UFUNCTION(BlueprintCallable, Category="Entity")
	AActor* GetActorByTag(FGameplayTag ActorTag) const;

	UFUNCTION(BlueprintCallable, Category="Entity")
	static AActor* GetActorByTagStatic(const UObject* WorldContext, FGameplayTag ActorTag);

	UFUNCTION(BlueprintCallable, Category="Entity")
	FGuid GetActorGuid(FGameplayTag ActorTag) const;

private:
	// Startup publishes the complete, validated role table before any PostLoadInit callback.
	friend class FFOLDWorldRestore;
	const UFOLDIdentityComponent* FindIdentity(FGameplayTag ActorTag) const;
	TMap<FGameplayTag, TWeakObjectPtr<UFOLDIdentityComponent>> ActorRefs;
};
