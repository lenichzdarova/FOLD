#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "GameplayAbilities/FOLDAbilityTagRelationshipMapping.h"
#include "FOLDAbilitySystemComponent.generated.h"

UCLASS(BlueprintType, meta=(BlueprintSpawnableComponent))
class FALLOUTOLD_API UFOLDAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	void InitializeCharacter(AActor& Character);
	virtual FGameplayEffectContextHandle MakeEffectContext() const override;

	UFUNCTION(BlueprintCallable, Category="Health")
	bool ApplyHealthDelta(AActor* TargetActor, float Delta);

	UPROPERTY(EditDefaultsOnly, Category="Abilities")
	TObjectPtr<UFOLDAbilityTagRelationshipMapping> Relationships;

	virtual void ApplyAbilityBlockAndCancelTags(const FGameplayTagContainer& AbilityTags,
		UGameplayAbility* RequestingAbility, bool bEnableBlockTags, const FGameplayTagContainer& BlockTags,
		bool bExecuteCancelTags, const FGameplayTagContainer& CancelTags) override;
};
