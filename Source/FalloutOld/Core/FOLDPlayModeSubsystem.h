#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "FOLDPlayModeSubsystem.generated.h"

class APawn;
struct FFOLDCombatPlacement;

UENUM(BlueprintType)
enum class EFOLDPlayMode : uint8
{
	Exploration,
	Combat
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFOLDPlayModeChanged, EFOLDPlayMode, PreviousMode, EFOLDPlayMode, NewMode);

// World-wide movement and interaction rules. Encounter participants and turns belong to combat.
UCLASS(BlueprintType)
class FALLOUTOLD_API UFOLDPlayModeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="FOLD|Play Mode")
	EFOLDPlayMode GetMode() const { return Mode; }

	UFUNCTION(BlueprintPure, Category="FOLD|Play Mode")
	bool IsInCombat() const { return Mode == EFOLDPlayMode::Combat; }

	UFUNCTION(BlueprintPure, Category="FOLD|Play Mode")
	FGameplayTag GetModeTag() const;

	// Returns true only for a completed transition. Recursive changes are rejected.
	UFUNCTION(BlueprintCallable, Category="FOLD|Play Mode")
	bool SetMode(EFOLDPlayMode NewMode);

	UFUNCTION(BlueprintCallable, Category="FOLD|Play Mode")
	bool ToggleCombatMode();

	// An encounter supplies all participants, including when already in manual grid mode.
	bool EnterCombat(const FFOLDCombatPlacement& Placement);

	// Published once existing commands have stopped and character tags are up to date.
	UPROPERTY(BlueprintAssignable, Category="FOLD|Play Mode")
	FFOLDPlayModeChanged OnModeChanged;

	DECLARE_EVENT(UFOLDPlayModeSubsystem, FBeforeModeChange);
	FBeforeModeChange& BeforeModeChange() { return BeforeChange; }

	DECLARE_EVENT_OneParam(UFOLDPlayModeSubsystem, FApplyModeTag, FGameplayTag);
	FApplyModeTag& ApplyModeTag() { return ApplyTag; }

	bool IsChangingMode() const { return Phase != EPhase::Idle; }
	bool IsApplyingMode() const { return Phase == EPhase::Applying; }

private:
	bool ChangeMode(EFOLDPlayMode NewMode, const FFOLDCombatPlacement* Placement,
		TWeakObjectPtr<APawn> ManualHero = nullptr);

	enum class EPhase : uint8 { Idle, Applying, Notifying };
	EPhase Phase = EPhase::Idle;
	EFOLDPlayMode Mode = EFOLDPlayMode::Exploration;
	FBeforeModeChange BeforeChange;
	FApplyModeTag ApplyTag;
};
