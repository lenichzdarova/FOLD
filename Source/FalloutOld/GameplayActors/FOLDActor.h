#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Actor.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "Contracts/StorableObject.h"
#include "FOLDActor.generated.h"

UCLASS(Abstract)
class FALLOUTOLD_API AFOLDActor : public AActor, public IAbilitySystemInterface, public IStorableObject
{
	GENERATED_BODY()

public:

	AFOLDActor();

protected:

	virtual void BeginPlay() override;

public:
	UPROPERTY(BlueprintReadWrite)
	FGameplayTagContainer GameplayTags;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "ID", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UFOLDIdentityComponent> IDComponent;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "Abilities", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UFOLDAbilitySystemComponent> AbilitySystemComponent;
public:
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void PostLoadInit_Implementation() override;
};
