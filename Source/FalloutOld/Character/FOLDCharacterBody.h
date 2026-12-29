#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Entities/FOLDEntity.h"
#include "FOLDCharacterBody.generated.h"

class UFOLDCharacterDefinition;

UCLASS(meta=(DisplayName="Character body"))
class FALLOUTOLD_API UFOLDCharacterBodyFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Collision", meta=(ClampMin="0.1", Units="cm"))
	float Radius = 40.f;

	UPROPERTY(EditDefaultsOnly, Category="Collision", meta=(ClampMin="0.1", Units="cm"))
	float HalfHeight = 96.f;

	// Relative to the bottom of the capsule.
	UPROPERTY(EditDefaultsOnly, Category="Mesh")
	FVector MeshOffset = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, Category="Mesh")
	FRotator MeshRotation = FRotator(0, -90, 0);

	bool HasValidGeometry() const;
};

UCLASS()
class FALLOUTOLD_API UFOLDCharacterBodyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void ApplyGeometry(const UFOLDCharacterBodyFragment& Body);
	void ApplyDefinition(const UFOLDCharacterDefinition& Definition);
};
