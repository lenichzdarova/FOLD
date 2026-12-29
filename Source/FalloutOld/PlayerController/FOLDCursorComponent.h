#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mechanics/Interaction/FOLDInteraction.h"
#include "FOLDCursorComponent.generated.h"

class UPlayerControllerConfig;
class UWidgetCursor;
class UGameViewportClient;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class FALLOUTOLD_API UFOLDCursorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFOLDCursorComponent();
	void Initialize(const UPlayerControllerConfig& InConfig);
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	void Refresh();
	const FString& GetHint() const { return Hint; }
	bool IsAttack() const { return bAttack; }
	const FFOLDInteractionOption* GetPrimaryOption() const { return Options.IsEmpty() ? nullptr : &Options[0]; }
	const FFOLDInteractionQuery& GetFocus() const { return Focus; }

	UFUNCTION(BlueprintPure, Category="Interaction")
	TArray<FFOLDInteractionOption> GetFocusedOptions() const { return Options; }

private:
	void SetIcon(FGameplayTag Tag);

	UPROPERTY(Transient)
	TObjectPtr<const UPlayerControllerConfig> Config;

	UPROPERTY(Transient)
	TObjectPtr<UWidgetCursor> Widget;

	TWeakObjectPtr<UGameViewportClient> Viewport;
	TWeakPtr<SWidget> InstalledCursor;
	FGameplayTag CurrentIcon;
	FString Hint;
	bool bAttack = false;

	UPROPERTY(Transient)
	FFOLDInteractionQuery Focus;

	UPROPERTY(Transient)
	TArray<FFOLDInteractionOption> Options;
};
