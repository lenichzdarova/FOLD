#include "Character/FOLDCharacterFeatures.h"

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterExtensionComponent.h"
#include "Components/GameFrameworkComponentManager.h"
#include "Core/FOLDGameplayTags.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Engine/World.h"
#include "GameplayAbilities/Abilities/FOLDInteractionAbilities.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDInventory.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Mechanics/Interaction/InteractableActorComponent.h"
#include "World/FOLDCommunity.h"
#include "World/FOLDWorldObjects.h"

namespace
{
	using FFeature = TSubclassOf<UFOLDCharacterFeatureComponent>;
	using FFeatureClasses = TArray<FFeature>;

	const FFeatureClasses& FeaturesFor(const UFOLDEntityDefinition* Definition)
	{
		const auto* Fragment = Definition ? Cast<UFOLDCharacterFeaturesFragment>(
			Definition->FindFragment(UFOLDCharacterFeaturesFragment::StaticClass())) : nullptr;
		return Fragment ? Fragment->Components : GetDefault<UFOLDCharacterFeatureSettings>()->DefaultComponents;
	}

	FFeature FindFeature(const FFeatureClasses& Classes, FFeature Required)
	{
		for (const auto& Type : Classes)
			if (Type && Required && Type->IsChildOf(Required.Get())) return Type;
		return nullptr;
	}

	// Resolve dependencies before registration, independently of authoring order.
	bool Visit(FFeature Type, const FFeatureClasses& Classes, FFeatureClasses& Visiting,
		FFeatureClasses& Ordered, FString& Error)
	{
		if (Ordered.Contains(Type)) return true;
		if (Visiting.Contains(Type))
		{
			Error = FString::Printf(TEXT("Cyclic feature dependency at %s."), *Type->GetName());
			return false;
		}
		Visiting.Add(Type);
		FFOLDFeatureDependencies Requirements;
		Type.GetDefaultObject()->GatherDependencies(Requirements);
		for (const auto& Required : Requirements)
		{
			const auto Selected = FindFeature(Classes, Required);
			if (!Selected)
			{
				Error = FString::Printf(TEXT("%s requires %s."), *Type->GetName(), *GetNameSafe(Required.Get()));
				return false;
			}
			if (!Visit(Selected, Classes, Visiting, Ordered, Error)) return false;
		}
		Visiting.Pop();
		Ordered.Add(Type);
		return true;
	}

	bool ResolveFeatures(const UFOLDEntityDefinition* Definition, FFeatureClasses& Ordered, FString& Error)
	{
		const auto& Classes = FeaturesFor(Definition);
		TSet<const UClass*> Families;
		for (const auto& Type : Classes)
		{
			if (!Type || Type->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
			{
				Error = TEXT("Choose a concrete component for every character feature.");
				return false;
			}
			// A Blueprint specialization replaces its parent in the same feature slot.
			const UClass* Family = Type.Get();
			while (Family->GetSuperClass() != UFOLDCharacterFeatureComponent::StaticClass())
				Family = Family->GetSuperClass();
			if (Families.Contains(Family))
			{
				Error = FString::Printf(TEXT("Duplicate character feature %s."), *Family->GetName());
				return false;
			}
			Families.Add(Family);
		}
		FFeatureClasses Visiting;
		for (const auto& Type : Classes)
			if (!Visit(Type, Classes, Visiting, Ordered, Error)) return false;

		if (!Definition) return true;
		bool bHasFeatures = false;
		for (const auto& Part : Definition->Fragments)
		{
			if (!Part) continue;
			if (Part->IsA<UFOLDCharacterFeaturesFragment>())
			{
				if (bHasFeatures)
				{
					Error = TEXT("Only one Character features fragment is allowed.");
					return false;
				}
				bHasFeatures = true;
			}
			if (!Part->ValidateOwner(*Definition, Error)) return false;
		}
		return true;
	}

	bool HasRegisteredFeature(const AActor& Actor, FFeature Feature, FFOLDFeatureDependencies& Visiting)
	{
		const auto* Component = Feature ? Actor.FindComponentByClass(Feature.Get()) : nullptr;
		if (!Component || !Component->IsRegistered()) return false;
		const FFeature Type = Component->GetClass();
		if (Visiting.Contains(Type)) return false;
		Visiting.Add(Type);
		FFOLDFeatureDependencies Requirements;
		Type.GetDefaultObject()->GatherDependencies(Requirements);
		for (const auto& Required : Requirements)
			if (!HasRegisteredFeature(Actor, Required, Visiting)) return false;
		Visiting.Pop();
		return true;
	}
}

void UFOLDCharacterFeatureComponent::OnRegister()
{
	Super::OnRegister();
	if (auto* Actor = GetOwner<AFOLDCharacter>())
		if (auto* ASC = Cast<UFOLDAbilitySystemComponent>(Actor->GetAbilitySystemComponent())) ASC->RefreshAttack();
}

void UFOLDCharacterFeatureComponent::OnUnregister()
{
	Super::OnUnregister();
	if (auto* Actor = GetOwner<AFOLDCharacter>())
		if (auto* ASC = Cast<UFOLDAbilitySystemComponent>(Actor->GetAbilitySystemComponent())) ASC->RefreshAttack();
}

bool UFOLDCharacterFeatureComponent::CanChangeInitState(UGameFrameworkComponentManager* Manager,
	FGameplayTag CurrentState, FGameplayTag DesiredState) const
{
	const auto* Actor = GetOwner<AFOLDCharacter>();
	if (DesiredState == FOLDTags::Spawned) return Actor != nullptr;
	if (DesiredState == FOLDTags::DataAvailable) return Actor && Actor->GetEntityInstance();
	return Manager->HasFeatureReachedInitState(GetOwner(), UFOLDCharacterExtensionComponent::FeatureName, DesiredState);
}

bool UFOLDCharacterFeaturesFragment::Includes(const UFOLDEntityDefinition& Definition, FFeature Feature)
{
	return FindFeature(FeaturesFor(&Definition), Feature) != nullptr;
}

bool UFOLDCharacterFeaturesFragment::HasFeature(const AActor& Actor, FFeature Feature)
{
	FFOLDFeatureDependencies Visiting;
	return HasRegisteredFeature(Actor, Feature, Visiting);
}

bool UFOLDCharacterFeaturesFragment::Supports(const UFOLDCharacterInstance& Character, FFeature Feature)
{
	if (const auto* Actor = Character.GetRepresentation()) return HasFeature(*Actor, Feature);
	// Loadout creation and slot restoration run before an avatar exists.
	return FindFeature(FeaturesFor(Character.GetDefinition()), Feature) != nullptr;
}

bool UFOLDCharacterFeaturesFragment::Validate(const UFOLDEntityDefinition* Definition, FString& Error)
{
	FFeatureClasses Ordered;
	return ResolveFeatures(Definition, Ordered, Error);
}

bool UFOLDCharacterFeaturesFragment::Install(AFOLDCharacter& Actor)
{
	const auto* Instance = Actor.GetEntityInstance();
	if (!Instance) return false;
	FString Error;
	FFeatureClasses Ordered;
	if (!ResolveFeatures(Instance->GetDefinition(), Ordered, Error)) return false;
	for (const auto& Type : Ordered)
	{
		if (const auto* Existing = Actor.FindComponentByClass(Type.Get()))
		{
			if (!Existing->IsRegistered()) return false;
			continue;
		}
		auto* Component = NewObject<UFOLDCharacterFeatureComponent>(&Actor, Type.Get(), NAME_None, RF_Transient);
		Component->RegisterComponent();
		if (!IsValid(&Actor) || Actor.IsActorBeingDestroyed() || !IsValid(Component) || !Component->IsRegistered()) return false;
	}
	return true;
}

TArray<FFOLDInteractionOption> UFOLDDialogueParticipantComponent::GatherInteractionOptions_Implementation(
	const FFOLDInteractionQuery& Query) const
{
	auto* Target = GetOwner<AFOLDCharacter>();
	auto* System = Target && GetWorld() ? GetWorld()->GetSubsystem<UFOLDDialogueSubsystem>() : nullptr;
	if (!System || !System->CanTalk(Cast<AFOLDCharacter>(Query.Interactor.Get()), Target)) return {};
	const auto* Interaction = Target->FindComponentByClass<UInteractableActorComponent>();
	if (Interaction && !Interaction->IsActive()) return {};
	FFOLDInteractionOption Talk;
	Talk.Action = FOLDTags::Talk;
	Talk.Ability = UFOLDTalkInteraction::StaticClass();
	Talk.Label = NSLOCTEXT("FOLD", "Talk", "Поговорить");
	Talk.Priority = 100;
	if (Interaction) Talk.Cursor = Interaction->InteractionContextTag;
	return {Talk};
}

TArray<FFOLDInteractionOption> UFOLDBarterComponent::GatherInteractionOptions_Implementation(
	const FFOLDInteractionQuery& Query) const
{
	auto* Source = Cast<AFOLDCharacter>(Query.Interactor.Get());
	auto* Merchant = GetOwner<AFOLDCharacter>();
	const auto* Society = GetWorld() ? GetWorld()->GetSubsystem<UFOLDCommunity>() : nullptr;
	TArray<FFOLDInteractionOption> Options;
	if (Source && Merchant && Society && Society->CanTrade(*Source, *Merchant))
		UFOLDWorldInteraction::Offer(Options, FOLDTags::Trade, NSLOCTEXT("FOLD", "Trade", "Торговать"));
	return Options;
}

void UFOLDEquipmentUserComponent::Bind(UFOLDInventory& Inventory, UFOLDAbilitySystemComponent& Abilities)
{
	Unbind();
	BoundInventory = &Inventory;
	if (auto* Visuals = GetOwner()->FindComponentByClass<UFOLDActionPresentation>())
		Inventory.OnEquipmentChanged().AddUObject(Visuals, &UFOLDActionPresentation::Refresh);
	Inventory.BindAbilities(&Abilities);
}

void UFOLDEquipmentUserComponent::Unbind()
{
	auto* Inventory = BoundInventory.Get();
	BoundInventory.Reset();
	if (!Inventory) return;
	if (auto* Visuals = GetOwner()->FindComponentByClass<UFOLDActionPresentation>())
		Inventory->OnEquipmentChanged().RemoveAll(Visuals);
	Inventory->BindAbilities(nullptr);
}

void UFOLDEquipmentUserComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Unbind();
	Super::EndPlay(Reason);
}

void UFOLDWeaponUserComponent::GatherDependencies(FFOLDFeatureDependencies& Out) const
{
	Super::GatherDependencies(Out);
	Out.AddUnique(UFOLDEquipmentUserComponent::StaticClass());
}

const UFOLDWeaponFragment* UFOLDWeaponUserComponent::ActiveWeapon(const AFOLDCharacter& Actor)
{
	if (!UFOLDCharacterFeaturesFragment::HasFeature(Actor, StaticClass())) return nullptr;
	const auto* Character = Actor.CharacterExtension->GetCharacterInstance();
	const auto* Item = Character ? Character->Inventory->Gear().Weapon() : nullptr;
	return Item ? Item->Fragment<UFOLDWeaponFragment>() : nullptr;
}
