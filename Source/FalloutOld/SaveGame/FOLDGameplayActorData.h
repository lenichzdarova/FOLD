#pragma once

#include "CoreMinimal.h"
#include "SaveGame/FOLDGameplayComponentData.h"
#include "FOLDGameplayActorData.generated.h"

/** Сериализованные данные актора */
USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDGameplayActorData
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	TSubclassOf<AActor> ActorSubtype;
	UPROPERTY(SaveGame)
	FTransform Transform;
	UPROPERTY(SaveGame)
	FRotator ControlRotator = FRotator::ZeroRotator;
	UPROPERTY(SaveGame)
	TArray<uint8> SerializedData;
	UPROPERTY(SaveGame)
	TArray<FFOLDGameplayComponentData> Components;

	bool IsRestorable() const;
};
