// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "FalloutOld/SaveGame/FOLDGameplayActorData.h"
#include "FalloutOld/SaveGame/WorldPreset.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "WorldPresetSubsystem.generated.h"

/**
 * Подсистема хранящая данные об уровнях
 * Пресеты уровней и информация об Акторах.
 */
UCLASS()
class FALLOUTOLD_API UWorldPresetSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	private:	
	UPROPERTY()
	TMap<FString, FWorldPreset> Presets;
	//Айди не привязанные к присету карты - когда пресет создается в следствие перемещения игрока на другую карту
	UPROPERTY()
	TSet<FGuid> GlobalID;
public:
	void InitializeWorld(UWorld* World);				
	void ApplyPresetToWorld(UWorld* World, const FWorldPreset& Preset) const;
	// булевая переменная определяет надо ли сохранять игрока со спутниками. true = eсли игрок уходит с карты, то в пресет его
	//вносить не надо. 
	void MakePresetFromWorld(UWorld* World, bool bWritePlayerPartyToPreset = false);
	//AActor* SpawnStoredActor(FGuid ID) const;
private:
	void RestoreWorld(UWorld* World, const FWorldPreset* Preset) const;
};


