#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "GameplayAbilities/FOLDAbilityTagRelationshipMapping.h"
#include "FOLDAbilitySystemComponent.generated.h"

class UFOLDInventory;
struct FFOLDCombatChoice;

UCLASS(BlueprintType, meta=(BlueprintSpawnableComponent))
class FALLOUTOLD_API UFOLDAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	void InitializeCharacter(AActor& Character);

	// Each source may contribute several sets. A shared class keeps one GAS spec.
	void GrantAbilities(FGuid SourceID, UObject& Source, const TArray<TSubclassOf<UGameplayAbility>>& Types);
	void RevokeAbilities(FGuid SourceID);

	// Active attacks are source-specific and never share a spec with passive grants.
	void BindAttacks(UFOLDInventory* Inventory);
	void RefreshAttack();
	const FGameplayAbilitySpec* FindCombatSpec(const FFOLDCombatChoice& Choice) const;

	virtual FGameplayEffectContextHandle MakeEffectContext() const override;

	UFUNCTION(BlueprintCallable, Category="Health")
	bool ApplyHealthDelta(AActor* TargetActor, float Delta);

	UPROPERTY(EditDefaultsOnly, Category="Abilities")
	TObjectPtr<UFOLDAbilityTagRelationshipMapping> Relationships;

	virtual void ApplyAbilityBlockAndCancelTags(const FGameplayTagContainer& AbilityTags,
		UGameplayAbility* RequestingAbility, bool bEnableBlockTags, const FGameplayTagContainer& BlockTags,
		bool bExecuteCancelTags, const FGameplayTagContainer& CancelTags) override;

private:
	void RemoveAttack();
	TWeakObjectPtr<UFOLDInventory> AttackInventory;
	FGameplayAbilitySpecHandle AttackHandle;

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
