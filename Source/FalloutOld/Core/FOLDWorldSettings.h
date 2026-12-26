#pragma once

#include "CoreMinimal.h"
#include "GameFramework/WorldSettings.h"
#include "FOLDWorldSettings.generated.h"

class UFOLDExperienceDefinition;

UCLASS()
class FALLOUTOLD_API AFOLDWorldSettings : public AWorldSettings
{
	GENERATED_BODY()

public:
	// Empty inherits the project map binding or the default experience.
	UPROPERTY(EditAnywhere, Category="FOLD|Experience")
	TSoftObjectPtr<UFOLDExperienceDefinition> DefaultExperience;
};
