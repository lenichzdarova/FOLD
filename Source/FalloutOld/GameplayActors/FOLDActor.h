#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Actor.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "FOLDActor.generated.h"

UCLASS(Abstract)
class FALLOUTOLD_API AFOLDActor : public AActor, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AFOLDActor();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Identity")
	TObjectPtr<UFOLDIdentityComponent> IDComponent;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Abilities")
	TObjectPtr<UFOLDAbilitySystemComponent> AbilitySystemComponent;
};
