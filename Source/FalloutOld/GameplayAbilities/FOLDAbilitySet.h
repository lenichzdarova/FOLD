#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Engine/DataAsset.h"
#include "FOLDAbilitySet.generated.h"

class UAbilitySystemComponent;

// Own only grants made by this source. Blueprint and other sources retain their specs.
struct FALLOUTOLD_API FFOLDGrantedAbilities
{
	TArray<FGameplayAbilitySpecHandle> Handles;
	void Revoke(UAbilitySystemComponent& ASC);
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDAbilitySet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Abilities")
	TArray<TSubclassOf<UGameplayAbility>> Abilities;

	void Grant(UAbilitySystemComponent& ASC, FFOLDGrantedAbilities& OutGrants) const;
	static void GrantUnique(UAbilitySystemComponent& ASC, TSubclassOf<UGameplayAbility> Type,
		FFOLDGrantedAbilities& OutGrants);

	bool ValidateConfiguration(FString& OutError) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
