#pragma once

#include "CoreMinimal.h"
#include "SaveGame/FOLDSaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PersistentDataSubsystem.generated.h"

/**
 * система сохранения и загрузки
 */
UCLASS()
class FALLOUTOLD_API UPersistentDataSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	void SaveGame (FString Name);
	void LoadGame (FString Name);
};
