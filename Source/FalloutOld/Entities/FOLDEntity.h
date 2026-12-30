#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FOLDEntity.generated.h"

class UFOLDEntityExtensionComponent;
class UFOLDEntityDefinition;
class UFOLDCharacterDefinition;
class UFOLDCharacterInstance;
struct FFOLDCharacterDraft;
class UFOLDItemDefinition;
class UFOLDItemInstance;

UCLASS(Abstract, BlueprintType, Blueprintable, EditInlineNew, DefaultToInstanced)
class FALLOUTOLD_API UFOLDEntityFragment : public UObject
{
	GENERATED_BODY()

public:
	// Cross-fragment constraints checked before creating or restoring a character.
	virtual bool ValidateOwner(const UFOLDEntityDefinition& Definition, FString& Error) const { return true; }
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
	UFUNCTION(BlueprintPure, Category="Entity")
	FGuid GetInstanceID() const { return InstanceID; }

	UFUNCTION(BlueprintPure, Category="Entity")
	UFOLDEntityDefinition* GetDefinition() const { return Definition; }

	UFUNCTION(BlueprintPure, Category="Entity")
	FPrimaryAssetId GetDefinitionID() const;

	UFUNCTION(BlueprintPure, Category="Entity")
	AActor* GetRepresentation() const;

	virtual bool CanRepresentInWorld() const { return true; }

private:
	friend class UPersistentDataSubsystem;
	friend class UFOLDEntitySubsystem;
	friend class UFOLDEntityExtensionComponent;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Entity", meta=(AllowPrivateAccess="true"))
	FGuid InstanceID;

	UPROPERTY(BlueprintReadOnly, Category="Entity", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UFOLDEntityDefinition> Definition;

	TWeakObjectPtr<UFOLDEntityExtensionComponent> Representation;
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

	UFUNCTION(BlueprintCallable, Category="Entity")
	UFOLDCharacterInstance* ResolveCharacter(FGuid ID, UFOLDCharacterDefinition* Definition);

	UFUNCTION(BlueprintCallable, Category="Entity")
	UFOLDCharacterInstance* ResolveIndividual(FGuid ID, UFOLDCharacterDefinition* Definition,
		const FFOLDCharacterDraft& Draft, bool bOverrideProgression = false);

	UFUNCTION(BlueprintCallable, Category="Entity")
	UFOLDItemInstance* CreateItem(UFOLDItemDefinition* Definition, int32 Quantity = 1);

	UFUNCTION(BlueprintPure, Category="Entity")
	UFOLDItemInstance* FindItem(FGuid ID) const;

	UFOLDItemInstance* ResolveItem(FGuid ID, UFOLDItemDefinition* Definition, int32 InitialQuantity);
	bool Owns(const UFOLDEntityInstance* Instance) const;
	bool ReleaseItem(UFOLDItemInstance* Item);

	UFUNCTION(BlueprintCallable, Category="Entity")
	bool ResetForNewGame();

private:
	friend class UPersistentDataSubsystem;
	UPROPERTY(Transient)
	TMap<FGuid, TObjectPtr<UFOLDEntityInstance>> Instances;
};
