#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "GameFramework/Actor.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "TravelTriggerBase.generated.h"

UCLASS(Abstract, Blueprintable, Category="FOLD")
class FALLOUTOLD_API ATravelTriggerBase : public AActor
{
	GENERATED_BODY()

private:
	UPROPERTY(EditAnywhere, Category="Travel")
	bool bTravelEnabled = true;

	UPROPERTY(EditAnywhere, Category="FOLD")
	FGameplayTag TargetedSpawnZone;
	UPROPERTY(EditAnywhere, Category="FOLD")
	TSoftObjectPtr<UWorld> MapToLoad;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category= "ID", meta=(AllowPrivateAccess = "true"))
	TObjectPtr<UFOLDIdentityComponent> IDComponent;

public:

	ATravelTriggerBase();

protected:

	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
	virtual FString CreateLevelOpenOptions();

public:

	UFUNCTION(BlueprintCallable, Category="Travel")
	void SetActive(bool bActive);

	FGameplayTag GetTravelTarget() const {return TargetedSpawnZone;}
	void SetTravelTarget(const FGameplayTag NewTravelTarget) {TargetedSpawnZone = NewTravelTarget;}
};
