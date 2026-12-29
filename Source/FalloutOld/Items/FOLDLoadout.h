#pragma once

#include "CoreMinimal.h"
#include "Entities/FOLDEntity.h"
#include "GameplayTagContainer.h"
#include "FOLDLoadout.generated.h"

class UFOLDLootTable;

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDStartingItem
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category="Equipment")
	TObjectPtr<UFOLDItemDefinition> Item;

	UPROPERTY(EditDefaultsOnly, Category="Equipment", meta=(ClampMin="1"))
	int32 Quantity = 1;

	// Leave empty to store in the backpack.
	UPROPERTY(EditDefaultsOnly, Category="Equipment")
	FGameplayTag Slot;

	UPROPERTY(EditDefaultsOnly, Category="Equipment", meta=(ClampMin="0"))
	int32 LoadedRounds = 0;
};

UCLASS(meta=(DisplayName="Starting inventory"))
class FALLOUTOLD_API UFOLDLoadoutFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Equipment", meta=(TitleProperty="Item"))
	TArray<FFOLDStartingItem> Items;

	virtual bool ValidateOwner(const UFOLDEntityDefinition& Definition, FString& Error) const override;
	bool Initialize(UFOLDEntitySubsystem& Registry, UFOLDCharacterInstance& Character) const;
};

UCLASS(meta=(DisplayName="Defeat reward"))
class FALLOUTOLD_API UFOLDDefeatRewardFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Reward", meta=(ClampMin="0"))
	int32 Experience = 0;

	UPROPERTY(EditDefaultsOnly, Category="Reward")
	TObjectPtr<UFOLDLootTable> Loot;

	void Grant(UFOLDCharacterInstance& Victor, UFOLDCharacterInstance& Defeated) const;
};
