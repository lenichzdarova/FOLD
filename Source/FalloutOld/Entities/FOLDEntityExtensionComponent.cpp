#include "Entities/FOLDEntityExtensionComponent.h"

#include "Entities/FOLDEntity.h"
#include "GameFramework/Actor.h"
#include "GameplayActors/FOLDIdentityComponent.h"

bool UFOLDEntityExtensionComponent::Bind(UFOLDEntityInstance* Candidate)
{
	AActor* Actor = GetOwner();
	if (!IsValid(Actor) || Actor->IsActorBeingDestroyed() || !IsValid(Candidate)) return false;
	const auto* Registry = Candidate->GetTypedOuter<UFOLDEntitySubsystem>();
	const auto* Identity = Actor->FindComponentByClass<UFOLDIdentityComponent>();
	if (!Registry || Registry->GetGameInstance() != Actor->GetGameInstance() || !Identity
		|| Identity->GetID() != Candidate->GetInstanceID() || !Registry->Owns(Candidate)) return false;

	if (Instance) return Instance == Candidate && Candidate->Representation.Get() == this;
	if (Candidate->Representation.IsValid() || !Candidate->CanRepresentInWorld()) return false;
	Instance = Candidate;
	Candidate->Representation = this;
	return true;
}

void UFOLDEntityExtensionComponent::Unbind()
{
	if (Instance && Instance->Representation.Get() == this) Instance->Representation.Reset();
	Instance = nullptr;
}

void UFOLDEntityExtensionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Unbind();
	Super::EndPlay(Reason);
}

void UFOLDEntityExtensionComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	Unbind();
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}
