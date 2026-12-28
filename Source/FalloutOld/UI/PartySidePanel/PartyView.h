#pragma once

#include "Blueprint/UserWidget.h"
#include "PartyView.generated.h"

class UCharacterPortraitView;
class UFOLDParty;
class UVerticalBox;

UCLASS(Abstract)
class FALLOUTOLD_API UPartyView : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Party")
	TSubclassOf<UCharacterPortraitView> PortraitViewClass;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UVerticalBox> VerticalBox;

private:
	void OnPartyUpdate();
	void UnbindParty();
	TWeakObjectPtr<UFOLDParty> Party;
	FDelegateHandle PartyListener;
};
