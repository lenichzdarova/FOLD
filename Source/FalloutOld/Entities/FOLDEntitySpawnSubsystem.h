#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FOLDEntitySpawnSubsystem.generated.h"

class AFOLDCharacter;
class AFOLDItemActor;
class UFOLDCharacterInstance;
class UFOLDItemInstance;

// Actors live in this world only. Instance creation and ownership stay with the campaign.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDEntitySpawnSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Entity")
	AFOLDCharacter* SpawnCharacter(UFOLDCharacterInstance* Character, TSubclassOf<AFOLDCharacter> ActorClass,
		const FTransform& Transform);

	// Supply From for a drop. Only an unowned, unrepresented item can be spawned without it.
	UFUNCTION(BlueprintCallable, Category="Entity")
	AFOLDItemActor* SpawnItem(UFOLDItemInstance* Item, const FTransform& Transform,
		UFOLDCharacterInstance* From = nullptr);

	UFUNCTION(BlueprintCallable, Category="Entity")
	bool PickUpItem(AFOLDItemActor* Source, UFOLDCharacterInstance* Recipient);

	UFUNCTION(BlueprintPure, Category="Entity")
	bool CanPickUpItem(AFOLDItemActor* Source, UFOLDCharacterInstance* Recipient) const;
};
