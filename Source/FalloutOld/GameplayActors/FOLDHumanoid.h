#pragma once

#include "GameplayActors/FOLDCharacter.h"
#include "FOLDHumanoid.generated.h"

// A placeable representation for character definitions that use the standard biped rig.
UCLASS(Blueprintable)
class FALLOUTOLD_API AFOLDHumanoid : public AFOLDCharacter
{
	GENERATED_BODY()

public:
	explicit AFOLDHumanoid(const FObjectInitializer& Initializer);

#if WITH_EDITOR
	void ConfigurePlacement(UFOLDCharacterDefinition& Definition, FGameplayTag Role);
#endif

protected:
	virtual void BeginPlay() override;

private:
	void ApplyAppearance(const UFOLDCharacterDefinition& Definition);
};
