#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "FOLDAbilityTagRelationshipMapping.generated.h"

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDAbilityRelationship
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category="Ability")
	FGameplayTag AbilityTag;

	UPROPERTY(EditDefaultsOnly, Category="Ability")
	FGameplayTagContainer Required;

	UPROPERTY(EditDefaultsOnly, Category="Ability")
	FGameplayTagContainer BlockedBy;

	UPROPERTY(EditDefaultsOnly, Category="Ability")
	FGameplayTagContainer Blocks;

	UPROPERTY(EditDefaultsOnly, Category="Ability")
	FGameplayTagContainer Cancels;
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDAbilityTagRelationshipMapping : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Ability")
	TArray<FFOLDAbilityRelationship> Rules;

	bool Allows(const FGameplayTagContainer& Tags, const FGameplayTagContainer& Owned) const;
	void Expand(const FGameplayTagContainer& Tags, FGameplayTagContainer& Blocks, FGameplayTagContainer& Cancels) const;
};
