// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataAsset.h"
#include "Mechanics/Skills/SkillData.h"
#include "SkillListConfig.generated.h"

/**
 * 
 */
UCLASS()
class FALLOUTOLD_API USkillListConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere)
	TMap<FGameplayTag, FSkillData > Skills;
};
