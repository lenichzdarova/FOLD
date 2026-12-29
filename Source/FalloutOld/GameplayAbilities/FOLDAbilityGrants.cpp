#include "GameplayAbilities/FOLDAbilitySystemComponent.h"

#include "Abilities/GameplayAbility.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityCombat.h"

void UFOLDAbilitySystemComponent::GrantAbilities(FGuid SourceID, UObject& Source,
	const TArray<TSubclassOf<UGameplayAbility>>& Types)
{
	if (!SourceID.IsValid() || !IsValid(&Source)) return;
	for (const auto& Type : Types)
	{
		if (!Type || Type->HasAnyClassFlags(CLASS_Abstract) || Type->IsChildOf(UFOLDGameplayAbilityAttack::StaticClass())) continue;
		auto& Providers = Grants.FindOrAdd(Type).Providers;
		if (Providers.ContainsByPredicate([SourceID](const FProvider& Entry) { return Entry.ID == SourceID; })) continue;

		Providers.Add(FProvider{SourceID, &Source});
		PendingGrants.AddUnique(Type);
	}
	UpdateGrants();
}

void UFOLDAbilitySystemComponent::RevokeAbilities(FGuid SourceID)
{
	for (auto& Pair : Grants)
	{
		const int32 Removed = Pair.Value.Providers.RemoveAll(
			[SourceID](const FProvider& Entry) { return Entry.ID == SourceID; });
		if (Removed) PendingGrants.AddUnique(Pair.Key);
	}
	UpdateGrants();
}

void UFOLDAbilitySystemComponent::UpdateGrants()
{
	// GAS callbacks can change the equipment or shut down this avatar synchronously.
	if (bUpdatingGrants) return;
	TGuardValue<bool> Guard(bUpdatingGrants, true);
	while (!PendingGrants.IsEmpty() && IsValid(this))
	{
		const auto Batch = MoveTemp(PendingGrants);
		for (const auto& Type : Batch)
		{
			if (!IsValid(this)) return;
			UpdateGrant(Type);
		}
	}
}

void UFOLDAbilitySystemComponent::UpdateGrant(TSubclassOf<UGameplayAbility> Type)
{
	auto* Grant = Grants.Find(Type);
	if (!Grant) return;
	Grant->Providers.RemoveAll([](const FProvider& Entry) { return !Entry.Source.IsValid(); });
	if (Grant->Providers.IsEmpty())
	{
		const auto Handle = Grant->OwnedHandle;
		Grants.Remove(Type);
		if (Handle.IsValid()) ClearAbility(Handle);
		return;
	}

	UObject* Source = Grant->Providers[0].Source.Get();
	if (Grant->OwnedHandle.IsValid())
	{
		if (auto* Spec = FindAbilitySpecFromHandle(Grant->OwnedHandle, EConsiderPending::PendingAdd))
		{
			if (Spec->SourceObject.Get() != Source)
			{
				Spec->SourceObject = Source;
				MarkAbilitySpecDirty(*Spec, false);
			}
			return;
		}
	}

	// Respect specs owned by other GAS systems. Never adopt their handles.
	const auto* Existing = FindAbilitySpecFromClass(Type);
	if (Existing && !Existing->PendingRemove) return;

	FGameplayAbilitySpec NewSpec(Type, 1);
	NewSpec.SourceObject = Source;
	const auto Handle = GiveAbility(NewSpec);
	// GiveAbility can reallocate Grants through a nested grant.
	if (auto* Current = Grants.Find(Type)) Current->OwnedHandle = Handle;
}
