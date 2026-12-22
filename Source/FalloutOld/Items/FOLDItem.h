#pragma once

#include "CoreMinimal.h"
#include "Entities/FOLDEntity.h"
#include "GameFramework/Actor.h"
#include "FOLDItem.generated.h"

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
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDItemInstance : public UFOLDEntityInstance
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Item")
	bool SetQuantity(int32 NewQuantity);

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Item")
	FGuid Holder;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category="Item")
	int32 Quantity = 0;
};

UCLASS(Blueprintable)
class FALLOUTOLD_API AFOLDItemActor : public AActor
{
	GENERATED_BODY()

public:
	AFOLDItemActor();

	UFUNCTION(BlueprintCallable, Category="Item")
	void SetItem(UFOLDItemInstance* InItem);

	UFUNCTION(BlueprintImplementableEvent, Category="Item")
	void OnItemAssigned();

	UPROPERTY(Transient, BlueprintReadOnly, Category="Item")
	TObjectPtr<UFOLDItemInstance> Item;
};
