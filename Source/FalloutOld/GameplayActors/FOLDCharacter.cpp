#include "GameplayActors/FOLDCharacter.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Character/FOLDCharacterBody.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Components/CapsuleComponent.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDLog.h"
#include "World/FOLDCommunity.h"
#include "Engine/World.h"
#include "Character/FOLDCharacterInstance.h"
#include "Engine/GameInstance.h"
#include "Entities/FOLDEntityExtensionComponent.h"
#include "Components/GameFrameworkComponentManager.h"

AFOLDCharacter::AFOLDCharacter(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Body = CreateDefaultSubobject<UFOLDCharacterBodyComponent>(TEXT("Body"));
	Body->ApplyGeometry(*GetDefault<UFOLDCharacterBodyFragment>());
	Presentation = CreateDefaultSubobject<UFOLDActionPresentation>(TEXT("Presentation"));
	Combat = CreateDefaultSubobject<UFOLDCombatComponent>(TEXT("Combat"));
	Health = CreateDefaultSubobject<UFOLDHealthComponent>(TEXT("Health"));
	Hero = CreateDefaultSubobject<UFOLDHeroComponent>(TEXT("Hero"));
	Actions = CreateDefaultSubobject<UFOLDActionComponent>(TEXT("Actions"));
	CharacterExtension = CreateDefaultSubobject<UFOLDCharacterExtensionComponent>(TEXT("CharacterExtension"));
	AbilitySystemComponent = CreateDefaultSubobject<UFOLDAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	EntityExtension = CreateDefaultSubobject<UFOLDEntityExtensionComponent>(TEXT("EntityExtension"));
	IDComponent = CreateDefaultSubobject<UFOLDIdentityComponent>(TEXT("IDComponent"));
	Interactable = CreateDefaultSubobject<UInteractableActorComponent>(TEXT("InteractableComponent"));
}

void AFOLDCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (const auto* Definition = Template.Get())
	{
		if (const auto* Shape = Definition->GetBody()) Body->ApplyGeometry(*Shape);
	}
}

#if WITH_EDITOR
void AFOLDCharacter::ConfigurePlacement(UFOLDCharacterDefinition& Definition, FGameplayTag InRoleTag)
{
	Template = &Definition;
	IDComponent->Tag = InRoleTag;
	Body->ApplyDefinition(Definition);
}
#endif

void AFOLDCharacter::PreInitializeComponents()
{
	Super::PreInitializeComponents();
	UGameFrameworkComponentManager::AddGameFrameworkComponentReceiver(this);
}

UFOLDEntityInstance* AFOLDCharacter::GetEntityInstance() const
{
	return EntityExtension->GetEntityInstance();
}

FString AFOLDCharacter::CharacterName() const
{
	const auto* Instance = Cast<UFOLDCharacterInstance>(GetEntityInstance());
	const FText Name = Instance ? Instance->DisplayName() : FText::GetEmpty();
	return Name.IsEmpty() ? GetName() : Name.ToString();
}

void AFOLDCharacter::BeginPlay()
{
	auto* GI = GetGameInstance();
	auto* Registry = GI ? GI->GetSubsystem<UFOLDEntitySubsystem>() : nullptr;
	auto* Definition = Template.Get();
	if (Registry && Template.IsNull() && IDComponent->GetTag() == FOLDTags::Player
		&& !Registry->FindCharacter(IDComponent->GetID()))
	{
		const auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
		const auto* Experience = Manager ? Manager->GetExperience() : nullptr;
		if (Experience) Definition = Experience->DefaultPlayerDefinition.Get();
	}
	auto* Candidate = Registry && (Template.IsNull() || Definition)
		? Registry->ResolveCharacter(IDComponent->GetID(), Definition) : nullptr;
	const bool bBound = EntityExtension->Bind(Candidate) && UFOLDCharacterFeaturesFragment::Install(*this);
	if (bBound) CharacterExtension->Initialize(*AbilitySystemComponent);
	Super::BeginPlay();
	if (!IsValid(this) || IsActorBeingDestroyed()) return;
	if (!bBound)
	{
		UE_LOG(LogFOLDEntity, Error, TEXT("Cannot bind character %s to %s"), *IDComponent->GetID().ToString(), *GetName());
		Destroy();
		return;
	}
	// Listen first. Initialization may finish now or after another feature supplies its data.
	if (auto* Manager = GI ? GI->GetSubsystem<UGameFrameworkComponentManager>() : nullptr)
	{
		ReadyListener = Manager->RegisterAndCallForActorInitState(this, Actions->GetFeatureName(),
			FOLDTags::GameplayReady, FActorInitStateChangedDelegate::CreateUObject(this, &ThisClass::OnActionsReady), true);
	}
	if (!IsValid(this) || IsActorBeingDestroyed()) return;
	CharacterExtension->FinalizeStartup();
	if (IsValid(this) && !IsActorBeingDestroyed()) Actions->CheckDefaultInitialization();
}

void AFOLDCharacter::OnActionsReady(const FActorInitStateChangedParams& Params)
{
	if (bReadySent || IsActorBeingDestroyed()) return;
	bReadySent = true;
	// Installing an animation class can replace the anim instance. Link equipment layers afterwards.
	const auto* Instance = GetEntityInstance();
	if (const auto* Definition = Instance ? Cast<UFOLDCharacterDefinition>(Instance->GetDefinition()) : nullptr)
		if (const auto* Shape = Definition->GetBody()) Body->ApplyGeometry(*Shape);
	if (!IsValid(this) || IsActorBeingDestroyed()) return;
	// A stalled capsule can still move a few centimetres as avoidance changes direction.
	if (auto* AI = Cast<AAIController>(GetController()))
		if (auto* Path = AI->GetPathFollowingComponent())
			Path->SetBlockDetection(GetSimpleCollisionRadius() * 1.5f, .35f, 7);
	Presentation->Refresh();
	if (auto* Community = GetWorld()->GetSubsystem<UFOLDCommunity>()) Community->Register(*this);
	UGameFrameworkComponentManager::SendGameFrameworkComponentExtensionEvent(
		this, UGameFrameworkComponentManager::NAME_GameActorReady);
}

void AFOLDCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	auto* GI = GetGameInstance();
	if (auto* Manager = GI ? GI->GetSubsystem<UGameFrameworkComponentManager>() : nullptr)
	{
		if (ReadyListener.IsValid()) Manager->UnregisterActorInitStateDelegate(this, ReadyListener);
	}
	ReadyListener.Reset();
	bReadySent = false;
	Actions->Shutdown();
	CharacterExtension->Shutdown();
	UGameFrameworkComponentManager::RemoveGameFrameworkComponentReceiver(this);
	Super::EndPlay(Reason);
}

void AFOLDCharacter::Destroyed()
{
	// Super routes EndPlay first so GAS base values are captured before detachment.
	Super::Destroyed();
	EntityExtension->Unbind();
}

UAbilitySystemComponent* AFOLDCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}
