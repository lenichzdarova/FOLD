#pragma once

#include "CoreMinimal.h"
#include "Entities/FOLDEntity.h"
#include "GameplayAbilities/FOLDAbilitySet.h"
#include "FOLDCharacterDefinition.generated.h"

UCLASS(Blueprintable, BlueprintType)
class FALLOUTOLD_API UFOLDCharacterDefinition : public UFOLDEntityDefinition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TSoftObjectPtr<UTexture2D> Portrait;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TSoftObjectPtr<USkeletalMesh> Mesh;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	FText Name;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character", meta=(ClampMin="1"))
	int32 InitialHealth = 30;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character", meta=(ClampMin="0"))
	int32 InitialActionPoints = 8;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TArray<TObjectPtr<UFOLDAbilitySet>> AbilitySets;
};
