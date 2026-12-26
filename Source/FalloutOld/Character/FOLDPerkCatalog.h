#pragma once

#include "CoreMinimal.h"
#include "Character/FOLDProgressionSettings.h"
#include "Rules/FOLDCondition.h"
#include "FOLDPerkCatalog.generated.h"

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDStatModifiers
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Modifiers")
	FFOLDSpecialValues Special;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Modifiers", meta=(Categories="Character.Skills"))
	TMap<FGameplayTag, int32> Skills;
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDPerkRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perk", meta=(ClampMin="1"))
	int32 MinimumLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perk", meta=(ClampMin="1"))
	int32 RankLimit = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perk")
	FFOLDCondition Requirements;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Perk")
	FFOLDStatModifiers PerRank;
};

// Shared definitions only. Acquired ranks live on each character instance.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDPerkCatalog : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TMap<FGameplayTag, FFOLDPerkRule> Perks;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Character")
	TMap<FGameplayTag, FFOLDStatModifiers> Traits;

	FFOLDStatModifiers Collect(const FGameplayTagContainer& TraitTags, const FFOLDProgression& Sheet) const;
	bool ValidateConfiguration(FString& Error) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
