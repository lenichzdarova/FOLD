#pragma once

#include "CoreMinimal.h"
#include "SaveGame/FOLDGameplayActorData.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FOLDActorsDataStorage.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDActorsDataStorage : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	friend class UPersistentDataSubsystem;
	friend class FFOLDWorldRestoreTest;

	UPROPERTY()
	TMap<FGuid, FFOLDGameplayActorData> ActorsSerializedData;

public:
	bool StoreActors(const TMap<FGuid, TWeakObjectPtr<AActor>>& Actors);
	bool ContainsActorData(FGuid ID) const;
	FFOLDGameplayActorData GetActorData(FGuid ID) const;
};
