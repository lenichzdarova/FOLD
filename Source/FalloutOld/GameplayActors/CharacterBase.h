// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "CharacterTemplate.h"
#include "Character/FOLDCharacterExtensionComponent.h"
#include "IDComponent.h"
#include "FOLDAbilitySystemComponent.h"
#include "FalloutOld/SaveGame/StorableObject.h"
#include "GameFramework/Character.h"
#include "Interaction/InteractableActorComponent.h"
#include "CharacterBase.generated.h"

UCLASS(Blueprintable, Abstract)
class FALLOUTOLD_API ACharacterBase : public ACharacter, public IStorableObject, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category="Character")
	TSoftObjectPtr<UCharacterTemplate> Template;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Character")
	TObjectPtr<UFOLDCharacterExtensionComponent> CharacterExtension;

	ACharacterBase(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void PreInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "FOLD", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UFOLDAbilitySystemComponent> AbilitySystemComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "FOLD", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UIDComponent> IDComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "FOLD", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UInteractableActorComponent> Interactable;

public:
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
};
