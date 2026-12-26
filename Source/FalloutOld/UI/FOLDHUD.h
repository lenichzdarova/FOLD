#pragma once

#include "CoreMinimal.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "GameFramework/HUD.h"
#include "UIExtensionSystem.h"
#include "FOLDHUD.generated.h"

class UFOLDExperienceDefinition;
class UFOLDExperienceManagerComponent;
class UFOLDPrimaryGameLayout;

UCLASS(Blueprintable)
class FALLOUTOLD_API AFOLDHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void StartUI(const UFOLDExperienceDefinition& Experience);

	UFUNCTION()
	void OnModeChanged(EFOLDPlayMode PreviousMode, EFOLDPlayMode NewMode);

	void RefreshWidgets(EFOLDPlayMode Mode);

	TWeakObjectPtr<UFOLDExperienceManagerComponent> Manager;
	TWeakObjectPtr<UFOLDPrimaryGameLayout> RootLayout;
	FDelegateHandle ReadyHandle;
	FUIExtensionHandle NoticeHandle;
	TMap<int32, FUIExtensionHandle> WidgetHandles;
};
