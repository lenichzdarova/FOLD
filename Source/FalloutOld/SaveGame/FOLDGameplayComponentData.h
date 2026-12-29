#pragma once

#include "CoreMinimal.h"
#include "FOLDGameplayComponentData.generated.h"

USTRUCT()
struct FALLOUTOLD_API FFOLDGameplayComponentData
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	FName ComponentName = NAME_None;
	UPROPERTY(SaveGame)
	bool bRuntimeComponent = false;
	UPROPERTY(SaveGame)
	TSubclassOf<UActorComponent> ComponentSubtype;
	UPROPERTY(SaveGame)
	TArray<uint8> SerializedData;
};
