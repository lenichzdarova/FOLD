#include "GameplayActors/FOLDIdentityComponent.h"

#include "Core/FOLDActorRefSubsystem.h"
#include "Engine/World.h"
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
	/*
	 *Присваивает GUID для инстанса компонента (не для CDO). Вызывается при создании актора в режиме редактора и
	 *рантайм спавне. Чтобы присвоенные в редакторе айди не перезаписывались рантайм, делаем проверку на валидность.
	 */
	if (!IsTemplate() && !Guid.IsValid())
	{
		Guid = FGuid::NewGuid();
	}
}

void UFOLDIdentityComponent::RegisterActor()
{
	if (Tag.IsValid())
	{
		UFOLDActorRefSubsystem* RefSubsystem = GetWorld()->GetSubsystem<UFOLDActorRefSubsystem>();
		if (RefSubsystem) RefSubsystem->RegisterActor(GetOwner(), Tag, Guid);
		if (Tag == FOLDTags::Player.GetTag())
		{
			if (auto* Party = UFOLDStatics::GetPlayerParty(GetWorld())) Party->BindPlayer(Guid);
		}
	}
	if (GetOwner()->Implements<UStorableObject>())
	{
		IStorableObject::Execute_PostLoadInit(GetOwner());
	}
}


void UFOLDIdentityComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Tag.IsValid() && GetWorld())
	{
		auto* Registry = GetWorld()->GetSubsystem<UFOLDActorRefSubsystem>();
		if (Registry && Registry->GetActorGuid(Tag) == Guid)
		{
			AActor* Registered = Registry->GetActorByTag(Tag);
			if (!Registered || Registered == GetOwner()) Registry->UnregisterActor(Tag);
		}
	}
	Super::EndPlay(Reason);
}
