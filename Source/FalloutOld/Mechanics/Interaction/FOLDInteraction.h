#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "GameplayAbilitySpecHandle.h"
#include "Engine/HitResult.h"
#include "UObject/Interface.h"
#include "Rules/FOLDCondition.h"
#include "FOLDInteraction.generated.h"

class UGameplayAbility;
class UAbilitySystemComponent;
class FFOLDRuleScope;

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDInteractionQuery
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Interaction")
	TObjectPtr<AActor> Interactor;

	UPROPERTY(BlueprintReadOnly, Category="Interaction")
	FHitResult Hit;
};

UENUM(BlueprintType)
enum class EFOLDInteractionExecutor : uint8
{
	Interactor,
	Target
};

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDInteractionOption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	FGameplayTag Action;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	FText Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	FGameplayTag Cursor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction", meta=(ClampMin="1"))
	float Range = 160.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	EFOLDInteractionExecutor Executor = EFOLDInteractionExecutor::Interactor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	TSubclassOf<UGameplayAbility> Ability;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	FGameplayTagContainer RequiredTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	FGameplayTagContainer BlockedTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction")
	FFOLDCondition Condition;

	bool Matches(const FFOLDInteractionOption& Other) const;
	bool Allows(const FGameplayTagContainer& Tags, FFOLDRuleScope& Scope) const;
};

UINTERFACE(BlueprintType)
class FALLOUTOLD_API UFOLDInteractionTarget : public UInterface
{
	GENERATED_BODY()
};

class FALLOUTOLD_API IFOLDInteractionTarget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Interaction")
	TArray<FFOLDInteractionOption> GatherInteractionOptions(const FFOLDInteractionQuery& Query) const;
};

// Carries selection identity across the command event. The target supplies all live rules.
UCLASS()
class FALLOUTOLD_API UFOLDInteractionRequest : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FFOLDInteractionOption Selection;
	FGuid CommandID;
};

namespace FOLDInteraction
{
	FALLOUTOLD_API TArray<FFOLDInteractionOption> Gather(const FFOLDInteractionQuery& Query);
	FALLOUTOLD_API bool Resolve(const FFOLDInteractionQuery& Query, const FFOLDInteractionOption& Selection,
		FFOLDInteractionOption& OutOption);
	FALLOUTOLD_API bool InReachFrom(AActor* Source, AActor* Target, const FVector& Origin, float Range);
	FALLOUTOLD_API bool InReach(const FFOLDInteractionQuery& Query, float Range);
	// The callback runs before GAS can end even an instant ability. Return value means dispatched only.
	using FBeforeActivation = TFunctionRef<void(UAbilitySystemComponent&, FGameplayAbilitySpecHandle)>;
	bool ActivateResolved(const FFOLDInteractionQuery& Query, const FFOLDInteractionOption& Current,
		FBeforeActivation BeforeActivation);
	FALLOUTOLD_API bool Execute(const FFOLDInteractionQuery& Query, const FFOLDInteractionOption& Selection);
	FALLOUTOLD_API void SortAndDeduplicate(TArray<FFOLDInteractionOption>& Options);
}
