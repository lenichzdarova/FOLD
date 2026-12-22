#include "Character/FOLDCharacterExtensionComponent.h"
#include "GameFramework/Actor.h"

#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDHealthComponent.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityInteract.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityMove.h"
#include "Components/GameFrameworkComponentManager.h"
#include "Core/FOLDLog.h"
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
	// Existing blueprints may grant the same specs during BeginPlay.
	UFOLDAbilitySet::GrantUnique(ASC, UFOLDGameplayAbilityMove::StaticClass(), Grants);
	UFOLDAbilitySet::GrantUnique(ASC, UFOLDGameplayAbilityInteract::StaticClass(), Grants);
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
	if (auto* ASC = AbilitySystem.Get()) Grants.Revoke(*ASC);
	AbilitySystem.Reset();
	Instance = nullptr;
	bActorStarted = false;
}
