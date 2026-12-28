#pragma once

#include "CoreMinimal.h"
#include "Character/FOLDFeatureComponent.h"
#include "Rules/FOLDCondition.h"
#include "Rules/FOLDConsequence.h"
#include "GameplayAbilitySpec.h"
#include "Mechanics/Interaction/FOLDInteraction.h"
#include "Combat/FOLDCombatTypes.h"
#include "FOLDActionComponent.generated.h"

class UAbilitySystemComponent;
class FFOLDRuleScope;
struct FAbilityEndedData;

UENUM(BlueprintType)
enum class EFOLDActionResult : uint8
{
	Success, Cancelled, NotReady, InvalidTarget, OutOfRange, NotEnoughActionPoints,
	RequirementsNotMet, PathNotFound, Failed
};

USTRUCT(BlueprintType)
struct FFOLDActionRule
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category="Action")
	FFOLDCondition Condition;

	UPROPERTY(EditDefaultsOnly, Category="Action")
	FFOLDConsequence Effect;
};

// The owning character is the instigator. For movement only Hit.Location is required.
USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDActionRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	FGuid RequestID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	FGameplayTag ActionTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	FHitResult Hit;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	FFOLDCombatChoice Combat;

	// Optional for AI and script calls. UI pins the precise choice shown to the player.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	FFOLDInteractionOption Choice;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFOLDActionFinished, FGuid, RequestID, EFOLDActionResult, Result);

UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDActionComponent : public UFOLDFeatureComponent
{
	GENERATED_BODY()

public:
	virtual FName GetFeatureName() const override { return TEXT("FOLD.Actions"); }
	virtual bool CanChangeInitState(UGameFrameworkComponentManager* Manager, FGameplayTag CurrentState,
		FGameplayTag DesiredState) const override;
	virtual void HandleChangeInitState(UGameFrameworkComponentManager* Manager, FGameplayTag CurrentState,
		FGameplayTag DesiredState) override;

	UPROPERTY(BlueprintAssignable, Category="Action")
	FFOLDActionFinished OnFinished;

	UFUNCTION(BlueprintCallable, Category="Action")
	FGuid Submit(FFOLDActionRequest Request);

	UFUNCTION(BlueprintCallable, Category="Action")
	FGuid Enqueue(FFOLDActionRequest Request);

	UPROPERTY(EditDefaultsOnly, Category="Action", meta=(ClampMin="1"))
	int32 QueueLimit = 12;

	UFUNCTION(BlueprintCallable, BlueprintPure=false, Category="Action")
	EFOLDActionResult Evaluate(FFOLDActionRequest Request) const;

	UPROPERTY(EditDefaultsOnly, Category="Action")
	TMap<FGameplayTag, FFOLDActionRule> Rules;

	UFUNCTION(BlueprintCallable, Category="Action")
	void CancelActive();
	void Shutdown();
	bool OwnsAbility(FGameplayAbilitySpecHandle Handle) const { return Handle.IsValid() && Handle == ActiveHandle; }

	FGuid GetActiveID() const { return Active.RequestID.IsValid() ? Active.RequestID : DispatchingID; }
	void MarkPathFailure(FGameplayAbilitySpecHandle Handle);
	bool MeetsRule(FGameplayTag Action, FFOLDRuleScope& Scope) const;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	friend class FFOLDInteractionCompletionTest;
	EFOLDActionResult Prepare(FFOLDActionRequest& Request) const;
	void ApplyRule(FGameplayTag Action);
	void HandleModeChanging();
	void OnAbilityEnded(const FAbilityEndedData& Data);
	void StartInteraction();
	void TrackInteraction(UAbilitySystemComponent& Executor, FGameplayAbilitySpecHandle Handle);
	void Complete(EFOLDActionResult Result);

	UFUNCTION()
	void OnExecutorEndPlay(AActor* Actor, EEndPlayReason::Type Reason);

	UPROPERTY(Transient)
	FFOLDActionRequest Active;

	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
	FGameplayAbilitySpecHandle ActiveHandle;
	FDelegateHandle EndListener;
	TWeakObjectPtr<UAbilitySystemComponent> InteractionExecutor;
	TWeakObjectPtr<AActor> ExecutorActor;
	FDelegateHandle ExecutorListener;
	void CommitCombat();
	void Notify(FGuid ID, EFOLDActionResult Result);
	void FlushQueue();
	void ContinueQueue();
	FGuid Dispatch(FFOLDActionRequest Request);

	UPROPERTY(Transient)
	TArray<FFOLDActionRequest> Queue;

	FTimerHandle ImpactTimer;
	FTimerHandle QueueTimer;
	FGuid PreparedWeapon;
	FGuid DispatchingID;
	uint64 SubmissionSerial = 0;
	bool bPathFailed = false;
	bool bStopping = false;
};
