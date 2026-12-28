#pragma once

#include "CoreMinimal.h"
#include "Actions/FOLDActionComponent.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "Combat/FOLDEncounter.h"
#include "Combat/FOLDCombatLog.h"
#include "FOLDCombatSubsystem.generated.h"

class AFOLDCharacter;
class UFOLDTactics;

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

	bool CanAct(const AActor* Actor) const;
	EFOLDActionResult EvaluateAttack(AFOLDCharacter* Source, AFOLDCharacter* Target) const;
	EFOLDActionResult Attack(AFOLDCharacter* Source, AFOLDCharacter* Target);
	virtual void Deinitialize() override;

private:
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
	bool bNPCActed = false;
	double TurnStarted = 0.;
};
