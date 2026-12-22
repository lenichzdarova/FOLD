#include "CharacterBase.h"
#include "Components/GameFrameworkComponentManager.h"

ACharacterBase::ACharacterBase(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	CharacterExtension = CreateDefaultSubobject<UFOLDCharacterExtensionComponent>(TEXT("CharacterExtension"));
	AbilitySystemComponent = CreateDefaultSubobject<UFOLDAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	IDComponent = CreateDefaultSubobject<UIDComponent>(TEXT("IDComponent"));
	Interactable = CreateDefaultSubobject<UInteractableActorComponent>(TEXT("InteractableComponent"));
}

void ACharacterBase::PreInitializeComponents()
{
	Super::PreInitializeComponents();
	UGameFrameworkComponentManager::AddGameFrameworkComponentReceiver(this);
}

void ACharacterBase::BeginPlay()
{
	CharacterExtension->Initialize(IDComponent->GetID(), Template, *AbilitySystemComponent);
	Super::BeginPlay();
	if (IsValid(this)) CharacterExtension->GrantStartupAbilities();
}

void ACharacterBase::EndPlay(const EEndPlayReason::Type Reason)
{
	CharacterExtension->Shutdown();
	UGameFrameworkComponentManager::RemoveGameFrameworkComponentReceiver(this);
	Super::EndPlay(Reason);
}

UAbilitySystemComponent* ACharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}
