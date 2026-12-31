#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Contracts/FOLDPlayMode.h"
#include "Actions/FOLDActionComponent.h"
#include "FOLDInteractionPresenter.generated.h"

class UFOLDInteractionPopup;

UCLASS()
class FALLOUTOLD_API UFOLDInteractionPresenter : public UActorComponent
{
	GENERATED_BODY()

public:
	DECLARE_MULTICAST_DELEGATE_OneParam(FNotice, const FText&);
	FNotice OnNotice;

	DECLARE_MULTICAST_DELEGATE(FChanged);
	FChanged OnTargetChanged;
	void Aim(FFOLDActionRequest Order);
	void StopAiming();
	bool ChooseRecipient(FGuid ID);
	bool IsAiming() const { return Pending.ActionTag.IsValid(); }
	bool UpdateAim(const FFOLDInteractionQuery& Query, FString& Hint);
	const FFOLDActionRequest& Aimed() const { return Pending; }
	const FFOLDActionPreview& Estimate() const { return EstimateView; }

	void PrimaryAction();
	void OpenMenu();
	void Cancel();
	void ClosePopup();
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

	UPROPERTY(Transient)
	FFOLDInteractionQuery Focus;

	UPROPERTY(Transient)
	TArray<FFOLDInteractionOption> Options;

	TWeakObjectPtr<UFOLDInteractionPopup> Popup;

	UPROPERTY(Transient)
	FFOLDActionRequest Pending;
	FFOLDActionPreview EstimateView;
};
