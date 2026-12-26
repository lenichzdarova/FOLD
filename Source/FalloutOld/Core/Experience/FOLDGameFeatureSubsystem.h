#pragma once

#include "CoreMinimal.h"
#include "Subsystems/EngineSubsystem.h"
#include "FOLDGameFeatureSubsystem.generated.h"

namespace UE::GameFeatures { struct FResult; }

// Game Features are process-wide. PIE worlds may share an active or in-flight plugin.
UCLASS()
class UFOLDGameFeatureSubsystem final : public UEngineSubsystem
{
	GENERATED_BODY()

public:
	DECLARE_DELEGATE_OneParam(FOnActivated, bool);

	void Acquire(const FString& URL, FOnActivated Completion);
	void Release(const FString& URL);

private:
	struct FActivation
	{
		int32 Users = 0;
		bool bBorrowed = false;
		bool bPending = false;
		TArray<FOnActivated> Waiting;
	};

	void OnActivated(const UE::GameFeatures::FResult& Result, FString URL);
	void ReleaseIfUnused(const FString& URL);
	TMap<FString, FActivation> Activations;
};
