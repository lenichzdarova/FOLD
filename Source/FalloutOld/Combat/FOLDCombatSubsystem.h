#pragma once

#include "CoreMinimal.h"
#include "Combat/FOLDCombatTypes.h"
#include "Contracts/FOLDActionResult.h"
#include "Contracts/FOLDPlayMode.h"
#include "Subsystems/WorldSubsystem.h"
#include "Combat/FOLDEncounter.h"
#include "Combat/FOLDCombatLog.h"
#include "FOLDCombatSubsystem.generated.h"

class AFOLDCharacter;
class UFOLDTactics;

USTRUCT(BlueprintType)
struct FALLOUTOLD_API FFOLDCombatPreview
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Combat")
	EFOLDActionResult Result = EFOLDActionResult::NotReady;

	UPROPERTY(BlueprintReadOnly, Category="Combat")
	int32 Cost = 0;

	UPROPERTY(BlueprintReadOnly, Category="Combat")
	int32 Chance = 0;

	UPROPERTY(BlueprintReadOnly, Category="Combat")
	int32 DamageOnHit = 0;
};

enum class EFOLDEncounterStart : uint8
{
	Started, Busy, InvalidAllies, InvalidOpponents, NoPlacement, Rejected, Interrupted
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFOLDTurnChanged, AFOLDCharacter*, ActiveCharacter);

UCLASS()
class FALLOUTOLD_API UFOLDCombatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Combat")
	bool Start(const TArray<AFOLDCharacter*>& Allies, const TArray<AFOLDCharacter*>& Opponents);

	// Player side first, regardless of which participant provoked the encounter.
	UFUNCTION(BlueprintCallable, Category="Combat")
	bool StartHostilities(AFOLDCharacter* Player, AFOLDCharacter* Opponent, AFOLDCharacter* Initiator);

	// Run the caller's final prerequisite once, after validating both teams and
	// before publishing the new mode. A refusal leaves the current mode untouched.
	EFOLDEncounterStart TryStart(const TArray<AFOLDCharacter*>& Allies, const TArray<AFOLDCharacter*>& Opponents,
		TFunctionRef<bool()> Prepare, AFOLDCharacter* Initiator = nullptr);

	UFUNCTION(BlueprintCallable, Category="Combat")
	bool Join(AFOLDCharacter* Character, bool bOpponent);

	UFUNCTION(BlueprintPure, Category="Combat")
	int32 GetRound() const { return Encounter ? Encounter->Turns.Round() : 0; }

	UPROPERTY(BlueprintReadOnly, Transient, Category="Combat")
	TObjectPtr<UFOLDCombatLog> Journal;

	UFUNCTION(BlueprintPure, Category="Combat")
	bool HasEncounter() const { return Encounter != nullptr; }

	UFUNCTION(BlueprintCallable, Category="Combat")
	bool EndTurn(AFOLDCharacter* Character);

	UFUNCTION(BlueprintPure, Category="Combat")
	AFOLDCharacter* GetActive() const;

	UFUNCTION(BlueprintPure, Category="Combat")
	bool IsHostile(const AActor* First, const AActor* Second) const;

	UPROPERTY(BlueprintAssignable, Category="Combat")
	FFOLDTurnChanged OnTurnChanged;

	TArray<AFOLDCharacter*> EnemiesOf(const AFOLDCharacter* Source) const;
	bool CanAct(const AActor* Actor) const;
	UFUNCTION(BlueprintPure, Category="Combat")
	FFOLDCombatPreview Preview(AFOLDCharacter* Source, AFOLDCharacter* Target, const FFOLDCombatChoice& Choice) const;
	virtual void Deinitialize() override;

private:
	friend class UFOLDGameplayAbilityCombat;
	friend class FFOLDEntityCompositionTest;
	EFOLDActionResult Execute(AFOLDCharacter* Source, AFOLDCharacter* Target, const FFOLDCombatChoice& Choice);
	using FParticipant = UFOLDEncounter::FParticipant;

	UFUNCTION()
	void OnModeChanged(EFOLDPlayMode PreviousMode, EFOLDPlayMode NewMode);

	void UpdateTurn();
	void NextTurn();
	void Stop();
	bool BothSidesAlive() const;
	const FParticipant* Find(const AActor* Actor) const;

	UPROPERTY(Transient)
	TObjectPtr<UFOLDEncounter> Encounter;

	UPROPERTY(Transient)
	TObjectPtr<UFOLDTactics> Tactics;

	FTimerHandle Timer;
	bool bChanging = false;
	bool bAttacking = false;
	int32 Decisions = 0;
	int32 LastBudget = INDEX_NONE;
	double TurnStarted = 0.;
};
