#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Character/FOLDCharacterExtensionComponent.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "SaveGame/StorableObject.h"
#include "GameFramework/Character.h"
#include "Mechanics/Interaction/InteractableActorComponent.h"
#include "Actions/FOLDActionComponent.h"
#include "Character/FOLDHeroComponent.h"
#include "Character/FOLDHealthComponent.h"
#include "FOLDCharacter.generated.h"

UCLASS(Blueprintable, Abstract)
class FALLOUTOLD_API AFOLDCharacter : public ACharacter, public IStorableObject, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Character")
	TSoftObjectPtr<UFOLDCharacterDefinition> Template;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDCharacterExtensionComponent> CharacterExtension;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDActionComponent> Actions;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDHeroComponent> Hero;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDHealthComponent> Health;

	AFOLDCharacter(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void PreInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "FOLD", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UFOLDAbilitySystemComponent> AbilitySystemComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "FOLD", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UFOLDIdentityComponent> IDComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "FOLD", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInteractableActorComponent> Interactable;

public:
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
};
