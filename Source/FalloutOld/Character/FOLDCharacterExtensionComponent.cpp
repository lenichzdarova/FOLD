#include "Character/FOLDCharacterExtensionComponent.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityCombat.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Character/FOLDHealthComponent.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Components/GameFrameworkComponentManager.h"
#include "Entities/FOLDEntityProvider.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/World.h"
#include "Core/FOLDGameplayTags.h"

const FName UFOLDCharacterExtensionComponent::FeatureName(TEXT("FOLD.Character"));

UFOLDCharacterInstance* UFOLDCharacterExtensionComponent::GetCharacterInstance() const
{
	return Cast<UFOLDCharacterInstance>(IFOLDEntityProvider::Find(GetOwner()));
}

void UFOLDCharacterExtensionComponent::Initialize(UFOLDAbilitySystemComponent& ASC)
{
	if (AbilitySystem.IsValid() || !GetCharacterInstance()) return;
	AbilitySystem = &ASC;
	CheckDefaultInitialization();
}

bool UFOLDCharacterExtensionComponent::CanChangeInitState(UGameFrameworkComponentManager* Manager,
	FGameplayTag CurrentState, FGameplayTag DesiredState) const
{
	if (DesiredState == FOLDTags::Spawned) return GetOwner() != nullptr;
	if (DesiredState == FOLDTags::DataAvailable) return GetCharacterInstance() && AbilitySystem.IsValid();
	if (DesiredState == FOLDTags::DataInitialized)
	{
		return Manager->HaveAllFeaturesReachedInitState(GetOwner(), FOLDTags::DataAvailable, FeatureName);
	}
	return DesiredState == FOLDTags::GameplayReady && bActorStarted && AbilitySystem.IsValid();
}

void UFOLDCharacterExtensionComponent::HandleChangeInitState(UGameFrameworkComponentManager* Manager,
	FGameplayTag CurrentState, FGameplayTag DesiredState)
{
	auto* Instance = GetCharacterInstance();
	if (!Instance || !AbilitySystem.IsValid()) return;
	if (DesiredState == FOLDTags::DataInitialized)
	{
		auto& ASC = *AbilitySystem.Get();
		ASC.InitializeCharacter(*GetOwner());
		Instance->Apply(ASC);
		if (auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>())
		{
			Modes->ApplyModeTag().AddUObject(this, &UFOLDCharacterExtensionComponent::UpdateModeTag);
			UpdateModeTag(Modes->GetModeTag());
		}
		if (auto* Health = GetOwner()->FindComponentByClass<UFOLDHealthComponent>()) Health->Bind(ASC);
	}
	if (DesiredState != FOLDTags::GameplayReady) return;
	// The first source supplies the spec's SourceObject until that source is removed.
	auto Grant = [this](UObject& Source, const TArray<TSubclassOf<UGameplayAbility>>& Types)
	{
		if (!AbilitySystem.IsValid() || Types.IsEmpty()) return;
		const FGuid ID = FGuid::NewGuid();
		GrantSources.Add(ID);
		AbilitySystem->GrantAbilities(ID, Source, Types);
	};

	if (const auto* Definition = Cast<UFOLDCharacterDefinition>(Instance->GetDefinition()))
	{
		for (const auto& Set : Definition->AbilitySets)
		{
			if (Set) Grant(*Instance, Set->Abilities);
		}
	}
	auto* Scenario = UFOLDExperienceManagerComponent::Find(GetWorld());
	if (const auto* Experience = Scenario ? Scenario->GetExperience() : nullptr)
	{
		if (Experience->bEnableCombatCommands && Experience->bUseCampaign)
		{
			Grant(*Scenario, {UFOLDGameplayAbilityCombat::StaticClass()});
			if (AbilitySystem.IsValid()) AbilitySystem->BindAttacks(Instance->Inventory);
		}
		for (const auto& Set : Experience->CharacterAbilitySets)
		{
			if (Set) Grant(*Scenario, Set->Abilities);
		}
	}
	if (AbilitySystem.IsValid())
	{
		if (auto* Equipment = GetOwner()->FindComponentByClass<UFOLDEquipmentUserComponent>())
			Equipment->Bind(*Instance->Inventory, *AbilitySystem.Get());
	}
}

void UFOLDCharacterExtensionComponent::UpdateModeTag(FGameplayTag NewTag)
{
	if (AppliedModeTag == NewTag) return;
	// Other parties can cross this path. Grid steps, however, must stay on the reserved edge.
	if (auto* Character = Cast<ACharacter>(GetOwner()))
	{
		if (auto* Movement = Character->GetCharacterMovement())
		{
			// A long prediction horizon steers agents away from their neighbours' formation slots.
			const float Separation = 2.f * Character->GetSimpleCollisionRadius();
			Movement->AvoidanceConsiderationRadius = FMath::Min(Movement->AvoidanceConsiderationRadius, 1.5f * Separation);
			Movement->SetAvoidanceEnabled(NewTag == FOLDTags::ModeExploration);
		}
	}
	// Tag change callbacks can tear down the avatar synchronously.
	const FGameplayTag PreviousTag = AppliedModeTag;
	AppliedModeTag = FGameplayTag();
	if (PreviousTag.IsValid() && AbilitySystem.IsValid()) AbilitySystem->RemoveLooseGameplayTag(PreviousTag);
	if (NewTag.IsValid() && AbilitySystem.IsValid())
	{
		AppliedModeTag = NewTag;
		AbilitySystem->AddLooseGameplayTag(NewTag);
	}
}

void UFOLDCharacterExtensionComponent::FinalizeStartup()
{
	bActorStarted = true;
	CheckDefaultInitialization();
}

void UFOLDCharacterExtensionComponent::CaptureState()
{
	if (auto* Instance = GetCharacterInstance(); Instance && AbilitySystem.IsValid() && HasReachedInitState(FOLDTags::DataInitialized))
	{
		Instance->Capture(*AbilitySystem.Get());
	}
}

void UFOLDCharacterExtensionComponent::Shutdown()
{
	CaptureState();
	if (AbilitySystem.IsValid()) AbilitySystem->BindAttacks(nullptr);
	if (auto* Equipment = GetOwner()->FindComponentByClass<UFOLDEquipmentUserComponent>()) Equipment->Unbind();
	if (auto* Modes = GetWorld() ? GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr)
	{
		Modes->ApplyModeTag().RemoveAll(this);
	}
	UpdateModeTag(FGameplayTag());
	const auto Previous = AbilitySystem;
	const auto Sources = MoveTemp(GrantSources);
	AbilitySystem.Reset();
	bActorStarted = false;
	for (const auto& ID : Sources)
	{
		if (Previous.IsValid()) Previous->RevokeAbilities(ID);
	}
}
