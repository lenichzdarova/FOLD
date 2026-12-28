#pragma once

#include "CoreMinimal.h"
#include "FOLDAttributes.generated.h"

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDAttributes
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Strength = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Perception = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Endurance = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Charisma = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Intelligence = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Agility = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attributes", meta=(ClampMin="1", ClampMax="10"))
	int32 Luck = 5;

	int32 Total() const
	{
		return Strength + Perception + Endurance + Charisma + Intelligence + Agility + Luck;
	}

	bool IsValid() const;
};
