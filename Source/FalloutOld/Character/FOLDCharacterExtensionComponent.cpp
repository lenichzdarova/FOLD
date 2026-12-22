#include "Character/FOLDCharacterExtensionComponent.h"

#include "Character/FOLDCharacterInstance.h"
#include "CharacterTemplate.h"
#include "FOLDAbilitySystemComponent.h"
#include "Abilities/GameplayAbility_Interaction.h"
#include "Abilities/GameplayAbility_MoveToLocation.h"
#include "Components/GameFrameworkComponentManager.h"
#include "Engine/GameInstance.h"

void UFOLDCharacterExtensionComponent::Transition(EFOLDCharacterInitState Next)
{
	State = Next;
	OnStateChanged.Broadcast(State);
}

void UFOLDCharacterExtensionComponent::Initialize(FGuid ID, TSoftObjectPtr<UCharacterTemplate> TemplateAsset,
	UFOLDAbilitySystemComponent& ASC)
{
	if (State != EFOLDCharacterInitState::Spawned) return;
	auto* GI = GetOwner()->GetGameInstance();
	auto* Registry = GI ? GI->GetSubsystem<UFOLDCharacterRegistry>() : nullptr;
	auto* Definition = TemplateAsset.LoadSynchronous();
	if (!Registry || !ID.IsValid() || (!TemplateAsset.IsNull() && !Definition))
	{
		UE_LOG(LogTemp, Error, TEXT("Character data unavailable for %s"), *GetNameSafe(GetOwner()));
		Transition(EFOLDCharacterInitState::Failed);
		return;
	}
	Transition(EFOLDCharacterInitState::DataAvailable);
	Instance = Registry->Resolve(ID, Definition);
	if (!Instance)
	{
		Transition(EFOLDCharacterInitState::Failed);
		return;
	}
	Transition(EFOLDCharacterInitState::InstanceInitialized);
	AbilitySystem = &ASC;
	ASC.InitializeCharacter(*GetOwner());
	Instance->Apply(ASC);
	Transition(EFOLDCharacterInitState::AbilitySystemInitialized);
}

void UFOLDCharacterExtensionComponent::GrantStartupAbilities()
{
	if (State != EFOLDCharacterInitState::AbilitySystemInitialized || !AbilitySystem.IsValid()) return;
	UFOLDAbilitySystemComponent& ASC = *AbilitySystem.Get();
	Transition(EFOLDCharacterInitState::ComponentsInitialized);
	if (Instance->Definition)
	{
		for (const auto& Set : Instance->Definition->AbilitySets)
		{
			if (Set) Set->Grant(ASC, Grants);
		}
	}
	// Existing character blueprints grant these in BeginPlay. Fill only missing specs.
	UFOLDAbilitySet::GrantUnique(ASC, UGameplayAbility_MoveToLocation::StaticClass(), Grants);
	UFOLDAbilitySet::GrantUnique(ASC, UGameplayAbility_Interaction::StaticClass(), Grants);
	Transition(EFOLDCharacterInitState::GameplayReady);
	UGameFrameworkComponentManager::SendGameFrameworkComponentExtensionEvent(
		GetOwner(), UGameFrameworkComponentManager::NAME_GameActorReady);
}

void UFOLDCharacterExtensionComponent::CaptureState()
{
	if (State == EFOLDCharacterInitState::GameplayReady && Instance && AbilitySystem.IsValid())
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
	State = EFOLDCharacterInitState::Spawned;
}
