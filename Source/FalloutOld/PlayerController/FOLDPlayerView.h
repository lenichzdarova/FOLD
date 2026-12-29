#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FOLDPlayerView.generated.h"

UCLASS(Transient, NotBlueprintable)
class FALLOUTOLD_API AFOLDPlayerView final : public AActor
{
	GENERATED_BODY()

public:
	AFOLDPlayerView();
	void SetPanSpeed(float CentimetersPerSecond);
	void Pan(FVector2D Input, float DeltaSeconds);
	void Turn(float Input);
	virtual void Tick(float DeltaSeconds) override;

private:
	float PanSpeed = 0.f;
	float RemainingYaw = 0.f;
};
