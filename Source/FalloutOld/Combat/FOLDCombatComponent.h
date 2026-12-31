#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/FOLDCombatTypes.h"
#include "FOLDCombatComponent.generated.h"

class UFOLDCharacterInstance;

UCLASS()
class FALLOUTOLD_API UFOLDCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="Combat")
	bool IsTakingTurn() const { return bTakingTurn; }

	UFUNCTION(BlueprintCallable, Category="Health")
	void ApplyCondition(FFOLDConditionState Effect);

	UFUNCTION(BlueprintCallable, Category="Health")
	void Cure(EFOLDConditionType Type);
	bool TreatInjury(EFOLDBodyPart Part);

	int32 Severity(EFOLDConditionType Type, EFOLDBodyPart Part = EFOLDBodyPart::Torso) const;
	int32 MovementPenalty() const;
	int32 AccuracyPenalty() const;

private:
	UFOLDCharacterInstance* Character() const;
	bool BeginTurn();
	void EndTurn();
	friend class UFOLDCombatSubsystem;
	bool bTakingTurn = false;
};
