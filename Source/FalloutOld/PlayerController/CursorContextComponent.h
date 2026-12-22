#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interaction/FOLDInteraction.h"
#include "CursorContextComponent.generated.h"

class UFOLDInteractionPopup;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class FALLOUTOLD_API UCursorContextComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCursorContextComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void PrimaryAction();
	void OpenMenu();
	void Cancel();
	void ShowNotice(const FText& Message);

	UFUNCTION(BlueprintPure, Category="Interaction")
	TArray<FFOLDInteractionOption> GetFocusedOptions() const { return Options; }

private:
	void Refresh();
	void Select(int32 Index);
	void SendCommand(const FFOLDInteractionOption* Choice);
	void ShowPopup(bool bNotice, const TArray<FText>& Labels);
	void ClosePopup();
	void CancelMovement();

	UPROPERTY(Transient)
	FFOLDInteractionQuery Focus;

	UPROPERTY(Transient)
	TArray<FFOLDInteractionOption> Options;

	UPROPERTY(Transient)
	TObjectPtr<UFOLDInteractionPopup> Popup;

	bool bMenuOpen = false;
	FTimerHandle NoticeTimer;
};
