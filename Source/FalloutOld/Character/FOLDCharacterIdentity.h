#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Rules/FOLDAttributes.h"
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

	bool IsValid() const;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDCharacterDraft
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Creation")
	FFOLDIndividual Personal;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Creation")
	FFOLDAttributes Attributes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Creation")
	FGameplayTagContainer TaggedSkills;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Creation")
	FText Role;

	UPROPERTY(EditAnywhere, Category="Creation")
	FText Biography;

	UPROPERTY(EditAnywhere, Category="Creation")
	FFOLDCharacterDraft Draft;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDTraitCard
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Trait")
	FGameplayTag Trait;

	UPROPERTY(EditAnywhere, Category="Trait")
	FText Title;

	UPROPERTY(EditAnywhere, Category="Trait")
	FText Description;

	UPROPERTY(EditAnywhere, Category="Trait")
	FName Art;

	UPROPERTY(EditAnywhere, Category="Trait")
	FGameplayTagContainer Conflicts;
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

	UPROPERTY(EditDefaultsOnly, Category="Creation")
	TArray<FFOLDProfile> Profiles;

	UPROPERTY(EditDefaultsOnly, Category="Creation")
	TArray<FFOLDTraitCard> Cards;

	const FFOLDTraitCard* Card(FGameplayTag Tag) const
	{
		return Cards.FindByPredicate([Tag](const FFOLDTraitCard& Entry){ return Entry.Trait == Tag; });
	}
};
