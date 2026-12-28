#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mechanics/Interaction/FOLDInteraction.h"
#include "FOLDCursorComponent.generated.h"

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class FALLOUTOLD_API UFOLDCursorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFOLDCursorComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	void Refresh();
	const FString& GetHint() const { return Hint; }
	bool IsAttack() const { return bAttack; }
	const FFOLDInteractionOption* GetPrimaryOption() const { return Options.IsEmpty() ? nullptr : &Options[0]; }
	const FFOLDInteractionQuery& GetFocus() const { return Focus; }

	UFUNCTION(BlueprintPure, Category="Interaction")
	TArray<FFOLDInteractionOption> GetFocusedOptions() const { return Options; }

private:
	FString Hint;
	bool bAttack = false;

	UPROPERTY(Transient)
	FFOLDInteractionQuery Focus;

	UPROPERTY(Transient)
	TArray<FFOLDInteractionOption> Options;
};
