#pragma once

#include "CoreMinimal.h"
#include "Actions/FOLDActionComponent.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "FOLDEncounter.generated.h"

class AFOLDCharacter;
class UFOLDTactics;

enum class EFOLDEncounterStart : uint8
{
	Started, Busy, InvalidAllies, InvalidOpponents, NoPlacement, Rejected, Interrupted
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFOLDTurnChanged, AFOLDCharacter*, ActiveCharacter);

UCLASS(Config=Game)
class FALLOUTOLD_API UFOLDEncounter : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Combat")
	bool Start(const TArray<AFOLDCharacter*>& Allies, const TArray<AFOLDCharacter*>& Opponents);

	// Run the caller's final prerequisite once, after validating both teams and
	// before publishing the new mode. A refusal leaves the current mode untouched.
	EFOLDEncounterStart TryStart(const TArray<AFOLDCharacter*>& Allies, const TArray<AFOLDCharacter*>& Opponents,
		TFunctionRef<bool()> Prepare);

	UFUNCTION(BlueprintPure, Category="Combat")
	bool HasEncounter() const { return !Order.IsEmpty(); }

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
	struct FParticipant
	{
		TWeakObjectPtr<AFOLDCharacter> Character;
		int32 Initiative = 0;
		bool bNPC = false;
	};

	UFUNCTION()
	void OnModeChanged(EFOLDPlayMode PreviousMode, EFOLDPlayMode NewMode);

	void UpdateTurn();
	void NextTurn();
	void Stop();
	bool BothSidesAlive() const;
	const FParticipant* Find(const AActor* Actor) const;

	UPROPERTY(Config)
	int32 AttackCost = 3;

	UPROPERTY(Config)
	float AttackRange = 700.f;

	UPROPERTY(Config)
	float Damage = 6.f;

	UPROPERTY(Transient)
	TObjectPtr<UFOLDTactics> Tactics;

	TArray<FParticipant> Order;
	FTimerHandle Timer;
	int32 Current = INDEX_NONE;
	bool bChanging = false;
	bool bAttacking = false;
	bool bNPCActed = false;
	double TurnStarted = 0.;
};
