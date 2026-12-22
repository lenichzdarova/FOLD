#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FOLDHealthComponent.generated.h"

class UAbilitySystemComponent;
struct FOnAttributeChangeData;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFOLDHealthChanged, float, Previous, float, Current);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFOLDDeathChanged, bool, bIsDead);

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category="Health")
	FFOLDHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category="Health")
	FFOLDDeathChanged OnDeathChanged;

	UPROPERTY(BlueprintReadOnly, Category="Health")
	bool bDead = false;

	void Bind(UAbilitySystemComponent& Component);
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void OnChanged(const FOnAttributeChangeData& Change);
	void UpdateDeath(bool bNewDead);
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
	FDelegateHandle Listener;
};
