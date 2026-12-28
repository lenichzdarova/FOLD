#pragma once

#include "Blueprint/UserWidget.h"
#include "CharacterPortraitView.generated.h"

class UAbilitySystemComponent;
class UImage;
class UProgressBar;
class UFOLDCharacterInstance;
struct FOnAttributeChangeData;

UCLASS(Blueprintable, Abstract)
class FALLOUTOLD_API UCharacterPortraitView : public UUserWidget
{
	GENERATED_BODY()

public:
	void BindCharacter(UFOLDCharacterInstance& Character);

protected:
	virtual void NativeDestruct() override;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UImage> Portrait;

	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UProgressBar> HealthBar;

private:
	void OnHealthChanged(const FOnAttributeChangeData& Change);
	void UpdateHealth(float Current, float Maximum);
	void Unbind();

	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
	FDelegateHandle CurrentListener;
	FDelegateHandle MaximumListener;
};
