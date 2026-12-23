#include "Character/FOLDCharacterExtensionComponent.h"
#include "GameFramework/Actor.h"

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDHealthComponent.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDGameData.h"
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
	auto& ASC = *AbilitySystem.Get();
	if (const auto* Definition = Cast<UFOLDCharacterDefinition>(Instance->GetDefinition()))
	{
		for (const auto& Set : Definition->AbilitySets)
		{
			if (Set) Set->Grant(ASC, Grants);
		}
	}
	// Character-specific grants take precedence over scenario and project defaults.
	const auto* Scenario = UFOLDExperienceManagerComponent::Find(GetWorld());
	if (const auto* Experience = Scenario ? Scenario->GetExperience() : nullptr)
	{
		for (const auto& Set : Experience->CharacterAbilitySets)
		{
			if (Set) Set->Grant(ASC, Grants);
		}
	}
	const auto* Data = Scenario ? Scenario->GetGameData() : GetDefault<UFOLDGameData>();
	if (Data)
	{
		for (const auto& Type : Data->DefaultCharacterAbilities)
		{
			UFOLDAbilitySet::GrantUnique(ASC, Type, Grants);
		}
	}
	if (AbilitySystem.IsValid()) Instance->Inventory->BindAbilities(&ASC);
}

void UFOLDCharacterExtensionComponent::UpdateModeTag(FGameplayTag NewTag)
{
	if (AppliedModeTag == NewTag) return;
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
	if (auto* Instance = GetCharacterInstance()) Instance->Inventory->BindAbilities(nullptr);
	if (auto* Modes = GetWorld() ? GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr)
	{
		Modes->ApplyModeTag().RemoveAll(this);
	}
	UpdateModeTag(FGameplayTag());
	if (auto* ASC = AbilitySystem.Get()) Grants.Revoke(*ASC);
	AbilitySystem.Reset();
	bActorStarted = false;
}
