#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Entities/FOLDEntityProvider.h"
#include "FOLDEntityExtensionComponent.generated.h"

// The actor owns the link. The instance only observes its current representation.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDEntityExtensionComponent : public UActorComponent, public IFOLDEntityProvider
{
	GENERATED_BODY()

public:
	virtual UFOLDEntityInstance* GetEntityInstance() const override { return Instance; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
	friend class AFOLDItemActor;
	friend class AFOLDCharacter;
	friend class UFOLDEntitySpawnSubsystem;

	bool Bind(UFOLDEntityInstance* Candidate);
	void Unbind();

	UPROPERTY(Transient, DuplicateTransient)
	TObjectPtr<UFOLDEntityInstance> Instance;
};
