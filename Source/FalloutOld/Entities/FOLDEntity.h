#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FOLDEntity.generated.h"

class UFOLDCharacterDefinition;
class UFOLDCharacterInstance;
class UFOLDItemDefinition;
class UFOLDItemInstance;

UCLASS(Abstract, BlueprintType, Blueprintable, EditInlineNew, DefaultToInstanced)
class FALLOUTOLD_API UFOLDEntityFragment : public UObject
{
	GENERATED_BODY()
};

UCLASS(Abstract, BlueprintType)
class FALLOUTOLD_API UFOLDEntityDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Instanced, Category="Entity")
	TArray<TObjectPtr<UFOLDEntityFragment>> Fragments;

	UFUNCTION(BlueprintPure, Category="Entity", meta=(DeterminesOutputType="Type"))
	UFOLDEntityFragment* FindFragment(TSubclassOf<UFOLDEntityFragment> Type) const;
};

UCLASS(Abstract, BlueprintType)
class FALLOUTOLD_API UFOLDEntityInstance : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Entity")
	FGuid InstanceID;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Entity")
	TObjectPtr<UFOLDEntityDefinition> Definition;

	UFUNCTION(BlueprintPure, Category="Entity")
	FPrimaryAssetId GetDefinitionID() const;
};

UCLASS()
class FALLOUTOLD_API UFOLDEntitySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="Entity")
	UFOLDEntityInstance* FindEntity(FGuid ID) const;

	UFUNCTION(BlueprintPure, Category="Entity")
	UFOLDCharacterInstance* FindCharacter(FGuid ID) const;

	UFOLDCharacterInstance* ResolveCharacter(FGuid ID, UFOLDCharacterDefinition* Definition);

	UFUNCTION(BlueprintCallable, Category="Entity")
	UFOLDItemInstance* CreateItem(UFOLDItemDefinition* Definition, int32 Quantity = 1);

	void ReleaseItem(UFOLDItemInstance* Item);

	UFUNCTION(BlueprintCallable, Category="Entity")
	void ResetForNewGame() { Instances.Reset(); }

private:
	UPROPERTY(Transient)
	TMap<FGuid, TObjectPtr<UFOLDEntityInstance>> Instances;
};
