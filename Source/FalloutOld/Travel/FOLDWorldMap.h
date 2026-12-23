#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "FOLDWorldMap.generated.h"

USTRUCT(BlueprintType)
struct FFOLDRoute
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Route")
	TSoftObjectPtr<UWorld> Origin;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Route")
	TSoftObjectPtr<UWorld> Destination;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Route")
	FGameplayTag Arrival;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Route", meta=(ClampMin="1"))
	int32 Minutes = 60;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Route", meta=(ClampMin="0", ClampMax="100"))
	int32 EncounterChance = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Route")
	TSoftObjectPtr<UWorld> EncounterMap;

	bool PickDestination(FName From, int32 Roll, TSoftObjectPtr<UWorld>& OutMap, FGameplayTag& OutArrival) const;
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDWorldMap : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Travel")
	TMap<FName, FFOLDRoute> Routes;
};
