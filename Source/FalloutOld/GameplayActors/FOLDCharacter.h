#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "Entities/FOLDEntityProvider.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Character/FOLDCharacterExtensionComponent.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "Contracts/StorableObject.h"
#include "GameFramework/Character.h"
#include "Mechanics/Interaction/InteractableActorComponent.h"
#include "Actions/FOLDActionComponent.h"
#include "Character/FOLDHeroComponent.h"
#include "Character/FOLDHealthComponent.h"
#include "Combat/FOLDCombatComponent.h"
#include "Actions/FOLDActionPresentation.h"
#include "FOLDCharacter.generated.h"

struct FActorInitStateChangedParams;
class UFOLDCharacterBodyComponent;

UCLASS(Blueprintable)
class FALLOUTOLD_API AFOLDCharacter : public ACharacter, public IStorableObject, public IAbilitySystemInterface, public IFOLDEntityProvider
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Character")
	TSoftObjectPtr<UFOLDCharacterDefinition> Template;

	UPROPERTY(VisibleAnywhere, Category="Character")
	TObjectPtr<UFOLDCharacterBodyComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDCharacterExtensionComponent> CharacterExtension;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDActionComponent> Actions;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDHeroComponent> Hero;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDCombatComponent> Combat;

	UPROPERTY(VisibleAnywhere, Category="Presentation")
	TObjectPtr<UFOLDActionPresentation> Presentation;

	AFOLDCharacter(const FObjectInitializer& ObjectInitializer);
	virtual UFOLDEntityInstance* GetEntityInstance() const override;
	FString CharacterName() const;

#if WITH_EDITOR
	void ConfigurePlacement(UFOLDCharacterDefinition& Definition, FGameplayTag InRoleTag);
#endif

private:
	friend class UFOLDEntitySpawnSubsystem;
	void OnActionsReady(const FActorInitStateChangedParams& Params);
	FDelegateHandle ReadyListener;
	bool bReadySent = false;

	UPROPERTY(VisibleAnywhere, Category="Entity")
	TObjectPtr<UFOLDEntityExtensionComponent> EntityExtension;

protected:
	virtual void PreInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Destroyed() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "FOLD", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UFOLDAbilitySystemComponent> AbilitySystemComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "FOLD", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UFOLDIdentityComponent> IDComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "FOLD", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInteractableActorComponent> Interactable;

public:
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
};
