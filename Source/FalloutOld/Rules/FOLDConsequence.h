#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "FOLDConsequence.generated.h"

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDConsequence
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Consequences")
	FGameplayTagContainer Add;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Consequences")
	FGameplayTagContainer Remove;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Consequences")
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Consequences")
	int32 ReputationDelta = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Consequences")
	int32 KarmaDelta = 0;

	bool IsValid() const;
};
