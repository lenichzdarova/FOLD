#pragma once

#include "Combat/FOLDCombatTypes.h"
#include "Components/ActorComponent.h"
#include "Entities/FOLDEntity.h"
#include "FOLDActionPresentation.generated.h"

class UAnimMontage;
class UAnimInstance;
class UStaticMesh;
class UStaticMeshComponent;

USTRUCT()
struct FFOLDActionAnimation
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category="Animation")
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditDefaultsOnly, Category="Animation")
	float ImpactSeconds = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category="Animation")
	FGameplayTag Cue;
};

UCLASS(meta=(DisplayName="Action presentation"))
class FALLOUTOLD_API UFOLDActionVisuals : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	FName Socket = TEXT("hand_r");

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	FTransform Offset;

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	FName OffSocket;

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	bool bHideHair = false;

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	bool bHideBeard = false;

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	bool bUseTint = false;

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	FLinearColor Tint = FLinearColor::White;

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	TSubclassOf<UAnimInstance> AnimationLayer;

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	TMap<EFOLDCombatAction, FFOLDActionAnimation> Actions;

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	TObjectPtr<UAnimMontage> HitReaction;

	UPROPERTY(EditDefaultsOnly, Category="Presentation")
	FGameplayTag HitCue;
};

// Rendering is optional. Only the action component may commit the command.
UCLASS()
class FALLOUTOLD_API UFOLDActionPresentation : public UActorComponent
{
	GENERATED_BODY()

public:
	bool OwnsVisual(const UActorComponent* Component) const;
	void Refresh();
	float Prepare(const FFOLDCombatChoice& Choice, AActor* Target);
	void Impact(AActor* Target);
	void Interrupt();
	void React();

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void Cue(FGameplayTag Tag, AActor* Target);
	void ClearEquipment();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Attachments;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> Playing;

	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> LinkedLayer;

	FGameplayTag PendingCue;
};
