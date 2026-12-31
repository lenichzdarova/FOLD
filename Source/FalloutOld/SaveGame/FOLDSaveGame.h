#pragma once

#include "CoreMinimal.h"
#include "Character/FOLDCharacterInstance.h"
#include "GameFramework/SaveGame.h"
#include "Dialogue/FOLDDialogueHistory.h"
#include "SaveGame/FOLDGameplayActorData.h"
#include "SaveGame/WorldPreset.h"
#include "Story/FOLDStoryDefinition.h"
#include "World/FOLDWorldSnapshot.h"
#include "Contracts/FOLDPartyOrder.h"
#include "FOLDSaveGame.generated.h"

USTRUCT()
struct FFOLDSavedDefinition
{
	GENERATED_BODY()

	UPROPERTY()
	FPrimaryAssetId ID;

	UPROPERTY()
	TSoftObjectPtr<UFOLDEntityDefinition> Asset;

	void Capture(const UFOLDEntityInstance& Instance);
	UFOLDEntityDefinition* Resolve() const;
};

USTRUCT()
struct FFOLDSavedCharacter
{
	GENERATED_BODY()

	UPROPERTY()
	FFOLDSavedDefinition Definition;

	UPROPERTY()
	FFOLDCharacterState Resources;

	UPROPERTY()
	FFOLDProgression Progression;

	UPROPERTY()
	TArray<FGuid> Items;

	UPROPERTY()
	TMap<FGameplayTag, FGuid> Equipment;

	UPROPERTY()
	bool bOffHand = false;
};

USTRUCT()
struct FFOLDSavedItem
{
	GENERATED_BODY()

	UPROPERTY()
	FFOLDSavedDefinition Definition;

	UPROPERTY()
	int32 Quantity = 0;

	UPROPERTY()
	int32 Rounds = 0;

	UPROPERTY()
	FName GroundMap;

	UPROPERTY()
	FGuid DroppedBy;
};

UCLASS()
class FALLOUTOLD_API UFOLDSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 10;

	UPROPERTY()
	int32 Version = 0;

	UPROPERTY()
	FGuid CampaignID;

	UPROPERTY()
	FName CurrentLevel;

	UPROPERTY()
	TArray<FGuid> Party;

	UPROPERTY()
	FFOLDPartyOrder PartyOrder;

	UPROPERTY()
	TMap<FName, FWorldPreset> Maps;

	UPROPERTY()
	TMap<FGuid, FFOLDGameplayActorData> Actors;

	UPROPERTY()
	TMap<FGuid, FFOLDSavedCharacter> Characters;

	UPROPERTY()
	TMap<FGuid, FFOLDSavedItem> Items;

	UPROPERTY()
	FFOLDWorldState Simulation;

	UPROPERTY()
	TMap<FPrimaryAssetId, FFOLDStoryInstance> Stories;

	UPROPERTY()
	TMap<FGuid, FGameplayTagContainer> DialogueMemory;

	UPROPERTY()
	FGameplayTagContainer DialogueRewards;

	UPROPERTY()
	TMap<FGuid, FFOLDDialogueHistory> DialogueHistory;

	TSet<FGuid> UnavailableMembers() const;
	bool Migrate();
	bool ValidateReferences() const;
	static bool Encode(UFOLDSaveGame* Save, TArray<uint8>& Bytes);
	static UFOLDSaveGame* Decode(const TArray<uint8>& Bytes);
};
