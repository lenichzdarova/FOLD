#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FOLDEncounterRoster.generated.h"

class AFOLDCharacter;

// A read-only strategy. Resolve participants from the current world without
// starting combat, issuing commands or mutating the party.
UCLASS(Blueprintable, BlueprintType)
class FALLOUTOLD_API UFOLDEncounterRoster : public UDataAsset
{
	GENERATED_BODY()

public:
	static const UFOLDEncounterRoster& ForWorld(const UWorld* World);

	UPROPERTY(EditDefaultsOnly, Category="Combat")
	bool bIncludeCompanions = true;

	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category="Combat")
	bool ResolveTeams(AFOLDCharacter* Instigator, AFOLDCharacter* Opponent,
		TArray<AFOLDCharacter*>& Allies, TArray<AFOLDCharacter*>& Opponents) const;
	virtual bool ResolveTeams_Implementation(AFOLDCharacter* Instigator, AFOLDCharacter* Opponent,
		TArray<AFOLDCharacter*>& Allies, TArray<AFOLDCharacter*>& Opponents) const;
};
