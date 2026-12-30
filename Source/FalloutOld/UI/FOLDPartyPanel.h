#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FOLDPartyPanel.generated.h"

UCLASS()
class FALLOUTOLD_API UFOLDPartyPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 168.f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
