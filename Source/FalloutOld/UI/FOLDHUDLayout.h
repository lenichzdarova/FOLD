#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "Input/UIActionBindingHandle.h"
#include "Widgets/UIExtensionPointWidget.h"
#include "FOLDHUDLayout.generated.h"

UCLASS(NotBlueprintable)
class UFOLDHUDPoint : public UUIExtensionPointWidget
{
	GENERATED_BODY()

public:
	void SetPoint(FGameplayTag Tag) { ExtensionPointTag = Tag; }
};

// A designer-authored widget tree can replace the default arrangement.
UCLASS(Blueprintable)
class FALLOUTOLD_API UFOLDHUDLayout : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual void NativeOnInitialized() override;
};
