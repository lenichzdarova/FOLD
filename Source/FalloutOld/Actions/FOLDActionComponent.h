#pragma once

#include "CoreMinimal.h"
#include "Contracts/FOLDActionResult.h"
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

USTRUCT(BlueprintType)
struct FFOLDActionRule
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category="Action")
	FFOLDCondition Condition;

	UPROPERTY(EditDefaultsOnly, Category="Action")
	FFOLDConsequence Effect;
};

struct FALLOUTOLD_API FFOLDActionPreview
{
	EFOLDActionResult Result = EFOLDActionResult::NotReady;
	FString Reason;
	bool bApproach = false;
	int32 MoveAP = 0;
	int32 ActionAP = 0;
	int32 Minutes = 0;
	int32 UnitsConsumed = 0;
	int32 Chance = 0;
	int32 Attempts = 0;

	bool CanAfford(int32 Available) const
	{
		return MoveAP >= 0 && ActionAP >= 0 && int64(MoveAP) + ActionAP <= Available;
	}
	static FString Describe(EFOLDActionResult Result);
};

// The owning character is the instigator. For movement only Hit.Location is required.
USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDActionRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	FGuid RequestID;

	// Actor identity comes from Hit. Pin entity identities too, in case an avatar is rebound.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	FGuid PerformerID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	FGuid TargetID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	FGuid OwnerID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	FGuid ItemID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	int32 Quantity = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	int32 ExpectedQuantity = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Action")
	EFOLDBodyPart Zone = EFOLDBodyPart::Torso;

	bool bPlayerOrder = false;

	// Optional paid treatment, tied to an active conversation.
	UPROPERTY()
	TWeakObjectPtr<AActor> Provider;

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
	FFOLDActionPreview Preview(FFOLDActionRequest Request) const;

	UPROPERTY(EditDefaultsOnly, Category="Action")
	TMap<FGameplayTag, FFOLDActionRule> Rules;

	UFUNCTION(BlueprintCallable, Category="Action")
	void CancelActive();
	void ReleaseControl(bool bKeepMove);
	void Shutdown();
	bool OwnsAbility(FGameplayAbilitySpecHandle Handle) const { return Handle.IsValid() && Handle == ActiveHandle; }

	FGuid GetActiveID() const { return Active.RequestID.IsValid() ? Active.RequestID : DispatchingID; }
	void MarkPathFailure(FGameplayAbilitySpecHandle Handle);
	bool MeetsRule(FGameplayTag Action, FFOLDRuleScope& Scope) const;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	friend class FFOLDInteractionCompletionTest;
	EFOLDActionResult Prepare(FFOLDActionRequest& Request, FFOLDActionPreview& View, bool bArrived = false) const;
	bool Remember(FGuid ID);
	void ApplyRule(FGameplayTag Action);
	void HandleModeChanging();
	void OnAbilityEnded(const FAbilityEndedData& Data, FGuid ID);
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

	TArray<FGuid> RecentRequests;
	FTimerHandle ImpactTimer;
	FTimerHandle QueueTimer;
	FGuid PreparedWeapon;
	FGameplayAbilitySpecHandle PreparedCombatHandle;
	FGuid DispatchingID;
	uint64 SubmissionSerial = 0;
	bool bPathFailed = false;
	bool bStopping = false;
};
