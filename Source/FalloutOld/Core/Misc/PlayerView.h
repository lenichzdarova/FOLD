#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "PlayerView.generated.h"

UCLASS(BlueprintType,Blueprintable)
class FALLOUTOLD_API APlayerView : public AActor
{
	GENERATED_BODY()

public:
	APlayerView();

protected:
	virtual void BeginPlay() override;

public:
	virtual void Tick(float DeltaTime) override;

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USpringArmComponent> SpringArm;

	float DefaultArmLength = 1300.0f;

	float DefaultViewAngle{-50.f};
	float RotationDelta;
	const float RotationValue = -90.f;
	float MoveSensitivity = 50.f;

public:
	UFUNCTION(BlueprintCallable)
	void Move(FVector2D Value);

	UFUNCTION(BlueprintCallable)
	void SetRotation(float value);
};
