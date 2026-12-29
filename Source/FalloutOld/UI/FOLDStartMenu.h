#pragma once

#include "CoreMinimal.h"
#include "UI/FOLDMenuScreen.h"
#include "FOLDStartMenu.generated.h"

class UButton;
class SBox;
enum class EFOLDSlotResult : uint8;

namespace FOLDRetro
{
	FString SlotMessage(EFOLDSlotResult Result);
}

UCLASS()
class FALLOUTOLD_API UFOLDStartMenu : public UFOLDMenuScreen
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	void Show(const FString& Error={});
	void StartGame();
	TSharedPtr<SBox> Host;
};

UCLASS()
class UFOLDRetroConfirm : public UFOLDMenuScreen
{
	GENERATED_BODY()

public:
	static void Ask(UCommonActivatableWidget& Source,const FString& Title,const FString& Detail,TFunction<void()> Accept);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	UFUNCTION()
	void Cancel();
	void Attach(UCommonActivatableWidget& Source, TFunction<void()> Accept);
	void Detach();
	friend class FFOLDScreenStateTest;
	TWeakObjectPtr<UCommonActivatableWidget> Origin;
	FDelegateHandle SourceClosed;

	UPROPERTY(Transient)
	TObjectPtr<UButton> CancelButton;
	TSharedPtr<SBox> Host;
	FString Prompt;
	FString Explanation;
	TFunction<void()> Confirm;
};
