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

	// Each source may contribute several sets. A shared class keeps one GAS spec.
	void GrantAbilities(FGuid SourceID, UObject& Source, const TArray<TSubclassOf<UGameplayAbility>>& Types);
	void RevokeAbilities(FGuid SourceID);

	virtual FGameplayEffectContextHandle MakeEffectContext() const override;

	UFUNCTION(BlueprintCallable, Category="Health")
	bool ApplyHealthDelta(AActor* TargetActor, float Delta);

	UPROPERTY(EditDefaultsOnly, Category="Abilities")
	TObjectPtr<UFOLDAbilityTagRelationshipMapping> Relationships;

	virtual void ApplyAbilityBlockAndCancelTags(const FGameplayTagContainer& AbilityTags,
		UGameplayAbility* RequestingAbility, bool bEnableBlockTags, const FGameplayTagContainer& BlockTags,
		bool bExecuteCancelTags, const FGameplayTagContainer& CancelTags) override;

private:
	struct FProvider
	{
		FGuid ID;
		TWeakObjectPtr<UObject> Source;
	};

	struct FGrant
	{
		TArray<FProvider> Providers;
		FGameplayAbilitySpecHandle OwnedHandle;
	};

	void UpdateGrants();
	void UpdateGrant(TSubclassOf<UGameplayAbility> Type);
	TMap<TSubclassOf<UGameplayAbility>, FGrant> Grants;
	TArray<TSubclassOf<UGameplayAbility>> PendingGrants;
	bool bUpdatingGrants = false;
};
