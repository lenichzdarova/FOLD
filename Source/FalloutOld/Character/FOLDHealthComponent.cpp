#include "Character/FOLDHealthComponent.h"
#include "GameFramework/Actor.h"

#include "Actions/FOLDActionComponent.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "Core/FOLDGameplayTags.h"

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
