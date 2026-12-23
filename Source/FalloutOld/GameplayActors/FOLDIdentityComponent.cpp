#include "GameplayActors/FOLDIdentityComponent.h"

#include "Core/FOLDActorRefSubsystem.h"
#include "Engine/World.h"
#include "Core/FOLDLog.h"
#include "SaveGame/StorableObject.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/Misc/FOLDParty.h"

UFOLDIdentityComponent::UFOLDIdentityComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bAutoActivate = true;
}

void UFOLDIdentityComponent::OnRegister()
{
	Super::OnRegister();
	// Duplicated map actors get a fresh ID. PIE and restored actors keep their IDs.
	if (!IsTemplate() && !Guid.IsValid())
	{
		Guid = FGuid::NewGuid();
	}
}

void UFOLDIdentityComponent::BeginPlay()
{
	Super::BeginPlay();
	// Runtime spawns do not go through the map restoration pass.
	if (Tag.IsValid() && IsValid(GetOwner())) RegisterRole();
}

bool UFOLDIdentityComponent::RegisterRole()
{
	if (!Guid.IsValid() || !IsValid(GetOwner())) return false;
	if (!Tag.IsValid()) return true;
	auto* Registry = GetWorld()->GetSubsystem<UFOLDActorRefSubsystem>();
	if (Registry && Registry->GetActorByTag(Tag) == GetOwner()) return true;
	if (!Registry || !Registry->RegisterActor(*this))
	{
		UE_LOG(LogFOLDEntity, Error, TEXT("Cannot register role %s for %s"), *Tag.ToString(), *GetNameSafe(GetOwner()));
		return false;
	}
	if (Tag == FOLDTags::Player.GetTag())
	{
		if (auto* Party = UFOLDStatics::GetPlayerParty(GetWorld())) Party->BindPlayer(Guid);
	}
	return true;
}

bool UFOLDIdentityComponent::RegisterActor()
{
	if (!RegisterRole()) return false;
	if (IsValid(GetOwner()) && GetOwner()->Implements<UStorableObject>())
	{
		IStorableObject::Execute_PostLoadInit(GetOwner());
	}
	return true;
}

void UFOLDIdentityComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Tag.IsValid() && GetWorld())
	{
		if (auto* Registry = GetWorld()->GetSubsystem<UFOLDActorRefSubsystem>()) Registry->UnregisterActor(*this);
	}
	Super::EndPlay(Reason);
}
