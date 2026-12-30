#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "FOLDCharacterIdentity.generated.h"

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDCharacterIdentity
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Identity")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Identity", meta=(ClampMin="0"))
	int32 Age = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Identity")
	FName Gender;
};

// None inherits. A catalog entry without geometry represents an explicit absence.
USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDCharacterAppearance
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Appearance")
	FName Body;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Appearance")
	FName Head;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Appearance")
	FName Hair;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Appearance")
	FName HairColor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Appearance")
	FName Beard;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Appearance")
	FName Skin;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Appearance")
	FName Portrait;

	FFOLDCharacterAppearance WithDefaults(const FFOLDCharacterAppearance& Defaults) const;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDIndividual
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Character")
	FFOLDCharacterIdentity Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Character")
	FFOLDCharacterAppearance Appearance;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Character")
	bool bOverrideTraits = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category="Character", meta=(EditCondition="bOverrideTraits"))
	FGameplayTagContainer Traits;
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDPlayerDefaults : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Creation", meta=(ClampMin="7", ClampMax="70"))
	int32 Budget = 40;

	UPROPERTY(EditDefaultsOnly, Category="Creation")
	int32 MinimumAge = 18;

	UPROPERTY(EditDefaultsOnly, Category="Creation")
	int32 MaximumAge = 65;

	UPROPERTY(EditDefaultsOnly, Category="Creation")
	int32 NameLimit = 22;

	UPROPERTY(EditDefaultsOnly, Category="Creation")
	TMap<FName, FText> Genders;

	UPROPERTY(EditDefaultsOnly, Category="Creation")
	FFOLDCharacterIdentity Initial;
};
