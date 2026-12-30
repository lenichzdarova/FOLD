#include "Character/FOLDHealthComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "World/FOLDCommunity.h"

#include "Actions/FOLDActionComponent.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "Core/FOLDGameplayTags.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Character/FOLDCharacterInstance.h"

void UFOLDHealthComponent::Bind(UAbilitySystemComponent& Component)
{
	if (AbilitySystem.IsValid()) return;
	AbilitySystem = &Component;
	const auto Health = UFOLDHealthSet::GetCurrentHealthAttribute();
	Listener = Component.GetGameplayAttributeValueChangeDelegate(Health).AddUObject(this, &UFOLDHealthComponent::OnChanged);
	UpdateDeath(Component.GetNumericAttribute(Health) <= 0.f);
}

void UFOLDHealthComponent::OnChanged(const FOnAttributeChangeData& Change)
{
	UpdateDeath(Change.NewValue <= 0.f);
	OnHealthChanged.Broadcast(Change.OldValue, Change.NewValue);
}

void UFOLDHealthComponent::UpdateDeath(bool bNewDead)
{
	if (bDead == bNewDead || !AbilitySystem.IsValid()) return;
	bDead = bNewDead;
	if (bDead)
	{
		AbilitySystem->AddLooseGameplayTag(FOLDTags::Dead);
		if (auto* Actions = GetOwner()->FindComponentByClass<UFOLDActionComponent>()) Actions->CancelActive();
		if (auto* Actor = Cast<AFOLDCharacter>(GetOwner()))
		{
			if (auto* Instance = Actor->CharacterExtension->GetCharacterInstance())
			{
				if (auto* World = Actor->GetWorld())
					if (auto* Community = World->GetSubsystem<UFOLDCommunity>()) Community->RecordDeath(*Actor);
				auto& Inventory = *Instance->Inventory;
				const auto Items = Inventory.Items();
				for (const auto& Item : Items)
				{
					const auto Slot = Inventory.Gear().SlotOf(Item);
					if (Slot.IsValid()) Inventory.Unequip(Slot);
				}
				Actor->Presentation->Refresh();
			}
		}
	}
	else AbilitySystem->RemoveLooseGameplayTag(FOLDTags::Dead);
	OnDeathChanged.Broadcast(bDead);
}

void UFOLDHealthComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto* ASC = AbilitySystem.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UFOLDHealthSet::GetCurrentHealthAttribute()).Remove(Listener);
		if (bDead) ASC->RemoveLooseGameplayTag(FOLDTags::Dead);
	}
	bDead = false;
	AbilitySystem.Reset();
	Super::EndPlay(Reason);
}
