#include "GameplayActors/FOLDCharacter.h"
#include "Core/FOLDGameplayTags.h"
#include "Components/GameFrameworkComponentManager.h"

AFOLDCharacter::AFOLDCharacter(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	Health = CreateDefaultSubobject<UFOLDHealthComponent>(TEXT("Health"));
	Hero = CreateDefaultSubobject<UFOLDHeroComponent>(TEXT("Hero"));
	Actions = CreateDefaultSubobject<UFOLDActionComponent>(TEXT("Actions"));
	CharacterExtension = CreateDefaultSubobject<UFOLDCharacterExtensionComponent>(TEXT("CharacterExtension"));
	AbilitySystemComponent = CreateDefaultSubobject<UFOLDAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	IDComponent = CreateDefaultSubobject<UFOLDIdentityComponent>(TEXT("IDComponent"));
	Interactable = CreateDefaultSubobject<UInteractableActorComponent>(TEXT("InteractableComponent"));
}

void AFOLDCharacter::PreInitializeComponents()
{
	Super::PreInitializeComponents();
	UGameFrameworkComponentManager::AddGameFrameworkComponentReceiver(this);
}

void AFOLDCharacter::BeginPlay()
{
	CharacterExtension->Initialize(IDComponent->GetID(), Template, *AbilitySystemComponent);
	Super::BeginPlay();
	if (!IsValid(this)) return;
	CharacterExtension->FinalizeStartup();
	Actions->CheckDefaultInitialization();
	if (Actions->HasReachedInitState(FOLDTags::GameplayReady))
	{
		UGameFrameworkComponentManager::SendGameFrameworkComponentExtensionEvent(
			this, UGameFrameworkComponentManager::NAME_GameActorReady);
	}
}

void AFOLDCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	Actions->Shutdown();
	CharacterExtension->Shutdown();
	UGameFrameworkComponentManager::RemoveGameFrameworkComponentReceiver(this);
	Super::EndPlay(Reason);
}

UAbilitySystemComponent* AFOLDCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}
