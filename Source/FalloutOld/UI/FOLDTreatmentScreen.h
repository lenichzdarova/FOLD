#pragma once

#include "CoreMinimal.h"
#include "UI/FOLDMenuScreen.h"
#include "Actions/FOLDActionComponent.h"
#include "FOLDTreatmentScreen.generated.h"

class AFOLDCharacter;
class SBox;

UCLASS()
class UFOLDTreatmentScreen : public UFOLDMenuScreen
{
	GENERATED_BODY()

public:
	static void Open(APlayerController* PC, FFOLDActionRequest Order);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnActivated() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	void Render();
	void Select(AFOLDCharacter* Target);
	void Confirm();
	TSharedPtr<SBox> Host;
	TWeakObjectPtr<AFOLDCharacter> Source;

	UPROPERTY()
	FFOLDActionRequest Request;
};
