#pragma once

#include "CoreMinimal.h"
#include "AActorBase.h"
#include "DoorBehaviourComponentBase.h"
#include "Interaction/Interactable.h"
#include "Interaction/InteractableActorComponent.h"
#include "DoorBase.generated.h"

UCLASS(Abstract)
class FALLOUTOLD_API ADoorBase : public AActorBase, public IInteractable, public IFOLDInteractionTarget
{
	GENERATED_BODY()

public:
	ADoorBase();

	UFUNCTION(BlueprintCallable, Category="Door")
	virtual void Open();

	UFUNCTION(BlueprintCallable, Category="Door")
	virtual void Close();

	UFUNCTION(BlueprintCallable, Category="Door")
	virtual void SetDoorState(bool bOpened);

	bool IsOpen() const { return bIsOpened; }
	bool IsMoving() const { return IsValid(Longest); }

	virtual void PostLoadInit_Implementation() override;
	virtual void Interact_Implementation(const AActor* InInstigator) override;
	virtual TArray<FFOLDInteractionOption> GatherInteractionOptions_Implementation(
		const FFOLDInteractionQuery& Query) const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(SaveGame, EditAnywhere, Category="Door")
	bool bIsOpened = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Interaction")
	TObjectPtr<UInteractableActorComponent> InteractableComponent;

private:
	void Animate(bool bOpened);

	UFUNCTION()
	void OnEvaluationCompleted();

	UPROPERTY(Transient)
	TObjectPtr<UDoorBehaviourComponentBase> Longest;
};
