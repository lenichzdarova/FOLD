#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "FOLDItem.generated.h"

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item", meta=(ClampMin="1"))
	int32 MaxStackSize = 1;
};

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDItemInstance : public UObject
{
	GENERATED_BODY()

public:
	// The owner must retain the instance through a reflected reference.
	UFUNCTION(BlueprintCallable, Category="Item")
	static UFOLDItemInstance* CreateItem(UObject* Owner, UFOLDItemDefinition* InDefinition, int32 InitialQuantity);

	UFUNCTION(BlueprintCallable, Category="Item")
	bool SetQuantity(int32 NewQuantity);
private:

	UPROPERTY(BlueprintReadOnly, Category="Item", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UFOLDItemDefinition> Definition;

	UPROPERTY(BlueprintReadOnly, Category="Item", meta=(AllowPrivateAccess="true"))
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
