#pragma once

#include "CoreMinimal.h"
#include "UI/PartySidePanel/CharacterPortraitView.h"
#include "UI/PartySidePanel/PartyViewModel.h"
#include "Blueprint/UserWidget.h"
#include "Components/VerticalBox.h"
#include "PartyView.generated.h"

UCLASS(Abstract)
class FALLOUTOLD_API UPartyView : public UUserWidget
{
	GENERATED_BODY()

	private:
	UPROPERTY()
	UPartyViewModel* ViewModel;

	public:
	UPartyViewModel* GetViewModel() { return ViewModel; }
	virtual void RemoveFromParent() override;
protected:
	virtual void NativeConstruct() override;
	UPROPERTY(BlueprintReadWrite)
	TSubclassOf<UCharacterPortraitView> PortraitViewClass;
	UPROPERTY()
	TArray<UCharacterPortraitView*> CharacterPortraitWidgets;
	UPROPERTY(meta = (BindWidget))
	UVerticalBox* VerticalBox;

	void OnPartyUpdate();
};
