#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Mechanics/Interaction/FOLDInteraction.h"
#include "FOLDInteractionPresenter.generated.h"

class UFOLDInteractionPopup;

UCLASS()
class FALLOUTOLD_API UFOLDInteractionPresenter : public UActorComponent
{
	GENERATED_BODY()

public:
	bool IsMenuOpen() const { return bMenuOpen; }
	void PrimaryAction();
	void OpenMenu();
	void Cancel();
	void ShowNotice(const FText& Message);
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleModeChanged(EFOLDPlayMode PreviousMode, EFOLDPlayMode NewMode);

	bool SnapshotFocus();
	void Select(int32 Index);
	void SendCommand(const FFOLDInteractionOption* Choice);
	void ShowPopup(bool bNotice, const TArray<FText>& Labels);
	void ClosePopup();

	UPROPERTY(Transient)
	FFOLDInteractionQuery Focus;

	UPROPERTY(Transient)
	TArray<FFOLDInteractionOption> Options;

	UPROPERTY(Transient)
	TObjectPtr<UFOLDInteractionPopup> Popup;

	bool bMenuOpen = false;
	FTimerHandle NoticeTimer;
};
