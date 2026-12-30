#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FOLDPresentation.generated.h"

class AFOLDCharacter;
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
	bool bUsesActionPoints = false;

	UPROPERTY(BlueprintReadOnly, Category="Presentation")
	int32 Level = 0;

	UPROPERTY(BlueprintReadOnly, Category="Presentation")
	int32 SkillPoints = 0;

	UPROPERTY(BlueprintReadOnly, Category="Presentation")
	int32 AvailablePerks = 0;

	UPROPERTY(BlueprintReadOnly, Category="Presentation")
	bool bActiveTurn = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFOLDReaction, AFOLDCharacter*, Character, float, HealthDelta);

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDPresentation : public UActorComponent
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="Presentation")
	bool BlocksGameplay() const;

	UFUNCTION(BlueprintPure, Category="Presentation")
	FFOLDCharacterView ReadCharacter(AFOLDCharacter* Character) const;

	UPROPERTY(BlueprintAssignable, Category="Presentation")
	FFOLDReaction OnReaction;

	void Highlight(UPrimitiveComponent* Component);

	UPROPERTY(EditAnywhere, Category="Presentation")
	bool bFollowCombat = true;

	UPROPERTY(EditAnywhere, Category="Presentation", meta=(ClampMin="0"))
	float CameraSpeed = 8.f;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	UFOLDPresentation();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UFUNCTION()
	void TurnChanged(AFOLDCharacter* Character);

	UFUNCTION()
	void HealthChanged(float Previous, float Current);

	void SelectionChanged();
	void Observe(AFOLDCharacter* Character);
	TWeakObjectPtr<AFOLDCharacter> Observed;
	TWeakObjectPtr<AFOLDCharacter> CameraTarget;
	TWeakObjectPtr<UPrimitiveComponent> Highlighted;
};
