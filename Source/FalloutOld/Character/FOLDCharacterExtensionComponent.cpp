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
#include "Core/FOLDLog.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/World.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/GameInstance.h"

const FName UFOLDCharacterExtensionComponent::FeatureName(TEXT("FOLD.Character"));

void UFOLDCharacterExtensionComponent::Initialize(FGuid ID, TSoftObjectPtr<UFOLDCharacterDefinition> TemplateAsset,
	UFOLDAbilitySystemComponent& ASC)
{
	if (Instance) return;
	auto* GI = GetOwner()->GetGameInstance();
	auto* Registry = GI ? GI->GetSubsystem<UFOLDEntitySubsystem>() : nullptr;
	auto* Definition = TemplateAsset.LoadSynchronous();
	if (Registry && (TemplateAsset.IsNull() || Definition))
	{
		Instance = Registry->ResolveCharacter(ID, Definition);
	}
	if (!Instance)
	{
		UE_LOG(LogFOLDEntity, Error, TEXT("Cannot initialize %s (%s)"), *GetNameSafe(GetOwner()), *ID.ToString());
		return;
	}
	AbilitySystem = &ASC;
	CheckDefaultInitialization();
}

bool UFOLDCharacterExtensionComponent::CanChangeInitState(UGameFrameworkComponentManager* Manager,
	FGameplayTag CurrentState, FGameplayTag DesiredState) const
{
	if (DesiredState == FOLDTags::Spawned) return GetOwner() != nullptr;
	if (DesiredState == FOLDTags::DataAvailable) return Instance && AbilitySystem.IsValid();
	if (DesiredState == FOLDTags::DataInitialized)
	{
		return Manager->HaveAllFeaturesReachedInitState(GetOwner(), FOLDTags::DataAvailable, FeatureName);
	}
	return DesiredState == FOLDTags::GameplayReady && bActorStarted && AbilitySystem.IsValid();
}

void UFOLDCharacterExtensionComponent::HandleChangeInitState(UGameFrameworkComponentManager* Manager,
	FGameplayTag CurrentState, FGameplayTag DesiredState)
{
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
	if (const auto* Definition = Cast<UFOLDCharacterDefinition>(Instance->Definition.Get()))
	{
		for (const auto& Set : Definition->AbilitySets)
		{
			if (Set) Set->Grant(ASC, Grants);
		}
	}
	// Character-specific grants take precedence over scenario and project defaults.
	const auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	if (const auto* Experience = Manager ? Manager->GetExperience() : nullptr)
	{
		for (const auto& Set : Experience->CharacterAbilitySets)
		{
			if (Set) Set->Grant(ASC, Grants);
		}
	}
	const auto* Data = Manager ? Manager->GetGameData() : GetDefault<UFOLDGameData>();
	if (Data)
	{
		for (const auto& Type : Data->DefaultCharacterAbilities)
		{
			UFOLDAbilitySet::GrantUnique(ASC, Type, Grants);
		}
	}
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
	if (Instance && AbilitySystem.IsValid() && HasReachedInitState(FOLDTags::DataInitialized))
	{
		Instance->Capture(*AbilitySystem.Get());
	}
}

void UFOLDCharacterExtensionComponent::Shutdown()
{
	CaptureState();
	if (auto* Modes = GetWorld() ? GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr)
	{
		Modes->ApplyModeTag().RemoveAll(this);
	}
	UpdateModeTag(FGameplayTag());
	if (auto* ASC = AbilitySystem.Get()) Grants.Revoke(*ASC);
	AbilitySystem.Reset();
	Instance = nullptr;
	bActorStarted = false;
}
