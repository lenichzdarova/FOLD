#pragma once

#include "CoreMinimal.h"
#include "Entities/FOLDEntity.h"
#include "Entities/FOLDEntityProvider.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Rules/FOLDCondition.h"
#include "FOLDItem.generated.h"

class AFOLDItemActor;
class UStaticMeshComponent;
class UFOLDAbilitySet;
class UFOLDIdentityComponent;
class FFOLDRuleScope;

UENUM()
enum class EFOLDItemOperation : uint8 { PickUp, Equip, Consume, Exchange };

UCLASS(meta=(DisplayName="Item requirements"))
class FALLOUTOLD_API UFOLDItemRulesFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Item")
	TMap<EFOLDItemOperation, FFOLDCondition> Conditions;
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDItemDefinition : public UFOLDEntityDefinition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item", meta=(ClampMin="1"))
	int32 MaxStackSize = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item")
	bool bAmmunition = false;

	// Dedicated quest and barter operations remain authoritative for story cargo.
	UPROPERTY(EditDefaultsOnly, Category="Item")
	bool bProtectedCargo = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Equipment")
	FGameplayTag Slot;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Equipment")
	TObjectPtr<UFOLDAbilitySet> Abilities;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trading", meta=(ClampMin="0"))
	int32 UnitPrice = 1;

	// Hundredths of the carrying unit used by ReadStats. Loot roll weight is unrelated.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item", meta=(ClampMin="0"))
	int32 Mass = 0;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item")
	TSubclassOf<AFOLDItemActor> WorldActorClass;

	bool Allows(EFOLDItemOperation Operation, FFOLDRuleScope& Scope) const;
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDItemInstance : public UFOLDEntityInstance
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Item")
	bool SetQuantity(int32 NewQuantity);

	template<class T>
	const T* Fragment() const
	{
		return GetDefinition() ? Cast<T>(GetDefinition()->FindFragment(T::StaticClass())) : nullptr;
	}

	int32 GetRounds() const { return Rounds; }
	int32 GetQuantity() const { return Quantity; }
	FGuid GetHolderID() const { return Holder; }
	FGuid GetDropOwner() const { return DroppedBy; }
	virtual bool CanRepresentInWorld() const override { return !Holder.IsValid() && Quantity > 0; }

private:
	friend class AFOLDItemActor;
	friend class UFOLDInventory;
	friend class UPersistentDataSubsystem;
	friend class UFOLDLoadoutFragment;
	friend class UFOLDEntitySubsystem;
	friend class UFOLDEntitySpawnSubsystem;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Item", meta=(AllowPrivateAccess="true"))
	FGuid Holder;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Item", meta=(AllowPrivateAccess="true"))
	int32 Quantity = 0;

	UPROPERTY(SaveGame)
	int32 Rounds = 0;

	// A map can be unloaded while it still owns the item.
	UPROPERTY(SaveGame)
	FName GroundMap;

	// Only dynamic drops carry an owner. Placed objects retain their authored identity.
	UPROPERTY(SaveGame)
	FGuid DroppedBy;

	bool bTransferring = false;
};

UCLASS(Blueprintable)
class FALLOUTOLD_API AFOLDItemActor : public AActor, public IFOLDEntityProvider
{
	GENERATED_BODY()

public:
	AFOLDItemActor();

	UPROPERTY(VisibleAnywhere, Category="Item")
	TObjectPtr<UStaticMeshComponent> DisplayMesh;

	UPROPERTY(EditDefaultsOnly, Category="Item")
	TObjectPtr<UStaticMesh> DropMesh;

	virtual UFOLDEntityInstance* GetEntityInstance() const override;

	UFUNCTION(BlueprintPure, Category="Item")
	UFOLDItemInstance* GetItem() const;

	UFUNCTION(BlueprintImplementableEvent, Category="Item")
	void OnItemAssigned();

	// Used only to create a new instance for a placed actor on its first visit.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item")
	TObjectPtr<UFOLDItemDefinition> ItemDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item", meta=(ClampMin="1"))
	int32 InitialQuantity = 1;

protected:
	virtual void BeginPlay() override;
	virtual void Destroyed() override;

private:
	friend class UFOLDEntitySpawnSubsystem;
	bool AssignItem(UFOLDItemInstance* Candidate);

	UPROPERTY(VisibleAnywhere, Category="Entity")
	TObjectPtr<UFOLDIdentityComponent> IDComponent;

	UPROPERTY(VisibleAnywhere, Category="Entity")
	TObjectPtr<UFOLDEntityExtensionComponent> EntityExtension;
};
