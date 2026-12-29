#include "Character/FOLDCharacterBody.h"

#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayActors/FOLDCharacterDefinition.h"

bool UFOLDCharacterBodyFragment::HasValidGeometry() const
{
	return FMath::IsFinite(Radius) && FMath::IsFinite(HalfHeight) && Radius > 0.f && HalfHeight >= Radius
		&& !MeshOffset.ContainsNaN() && !MeshRotation.ContainsNaN();
}

void UFOLDCharacterBodyComponent::ApplyGeometry(const UFOLDCharacterBodyFragment& Body)
{
	auto* Character = GetOwner<ACharacter>();
	if (!Character || !Body.HasValidGeometry()) return;

	auto* Capsule = Character->GetCapsuleComponent();
	if (Capsule->IsRegistered())
		Capsule->SetCapsuleSize(Body.Radius, Body.HalfHeight, false);
	else
		Capsule->InitCapsuleSize(Body.Radius, Body.HalfHeight);

	auto* Mesh = Character->GetMesh();
	if (Mesh)
	{
		const FVector Location = Body.MeshOffset - FVector(0, 0, Body.HalfHeight);
		Mesh->SetRelativeLocationAndRotation(Location, Body.MeshRotation);
		if (Character->IsActorInitialized()) Character->CacheInitialMeshOffset(Location, Body.MeshRotation);
	}
	if (Capsule->IsRegistered()) Character->GetCharacterMovement()->UpdateNavAgent(*Capsule);
}

void UFOLDCharacterBodyComponent::ApplyDefinition(const UFOLDCharacterDefinition& Definition)
{
	if (const auto* Shape = Definition.GetBody()) ApplyGeometry(*Shape);
	auto* Character = GetOwner<ACharacter>();
	auto* Mesh = Character ? Character->GetMesh() : nullptr;
	if (!Mesh) return;
	if (auto* Asset = Definition.Mesh.LoadSynchronous()) Mesh->SetSkeletalMeshAsset(Asset);
	if (Definition.Animation) Mesh->SetAnimInstanceClass(Definition.Animation);
}
