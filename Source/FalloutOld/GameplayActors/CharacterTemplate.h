// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FOLDAbilitySet.h"
#include "CharacterTemplate.generated.h"

/**
 * 
 */
UCLASS(Blueprintable, BlueprintType)
class FALLOUTOLD_API UCharacterTemplate : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UTexture2D> Portrait;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<USkeletalMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character", meta=(ClampMin="1"))
	int32 InitialHealth = 30;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character", meta=(ClampMin="0"))
	int32 InitialActionPoints = 8;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TArray<TObjectPtr<UFOLDAbilitySet>> AbilitySets;
};
