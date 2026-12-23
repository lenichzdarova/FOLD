#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FOLDPresentation.generated.h"

class AFOLDCharacter;
class UCommonActivatableWidget;
class UPrimitiveComponent;

USTRUCT(BlueprintType)
struct FFOLDCharacterView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Presentation")
	FGuid ID;

	UPROPERTY(BlueprintReadOnly, Category="Presentation")
	float Health = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Presentation")
	float Points = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Presentation")
	int32 Level = 0;

	UPROPERTY(BlueprintReadOnly, Category="Presentation")
	bool bActiveTurn = false;
};

UENUM(BlueprintType)
enum class EFOLDLayer : uint8
{
	HUD, Menu, Modal
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFOLDReaction, AFOLDCharacter*, Character, float, HealthDelta);

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDPresentation : public UActorComponent
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Presentation")
	UCommonActivatableWidget* Push(EFOLDLayer Layer, TSubclassOf<UCommonActivatableWidget> Type);

	UFUNCTION(BlueprintCallable, Category="Presentation")
	bool Pop();

	UFUNCTION(BlueprintPure, Category="Presentation")
	bool BlocksGameplay() const { return MenuCount + ModalCount > 0; }

	UFUNCTION(BlueprintPure, Category="Presentation")
	FFOLDCharacterView ReadCharacter(AFOLDCharacter* Character) const;

	UPROPERTY(BlueprintAssignable, Category="Presentation")
	FFOLDReaction OnReaction;

	void Highlight(UPrimitiveComponent* Component);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UFUNCTION()
	void TurnChanged(AFOLDCharacter* Character);

	UFUNCTION()
	void HealthChanged(float Previous, float Current);

	void Observe(AFOLDCharacter* Character);
	void RestoreInput();
	void OnScreenClosed();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCommonActivatableWidget>> Screens;

	TWeakObjectPtr<AFOLDCharacter> Observed;
	TWeakObjectPtr<UPrimitiveComponent> Highlighted;
	int32 MenuCount = 0;
	int32 ModalCount = 0;
	bool bChanging = false;
	bool bPreviousCursor = false;
};
