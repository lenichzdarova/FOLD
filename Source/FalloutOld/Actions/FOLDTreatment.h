#pragma once

#include "CoreMinimal.h"
#include "Actions/FOLDTargetAction.h"
#include "Combat/FOLDCombatTypes.h"
#include "Entities/FOLDEntity.h"
#include "FOLDTreatment.generated.h"

class UFOLDItemDefinition;

UCLASS(meta=(DisplayName="Medical service"))
class FALLOUTOLD_API UFOLDClinicFragment : public UFOLDEntityFragment
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="Clinic")
	TObjectPtr<UFOLDItemDefinition> Payment;

	UPROPERTY(EditDefaultsOnly, Category="Clinic")
	TMap<FGameplayTag, int32> Fees;
};

namespace FOLDTreatment
{
	const UFOLDClinicFragment* Clinic(AFOLDCharacter* Provider);
	TArray<EFOLDBodyPart> Injuries(AFOLDCharacter& Actor);
	inline int32 Healing(int32 Power, int32 Missing) { return FMath::Max(0, FMath::Min(Power, Missing)); }
	int32 MissingHP(AFOLDCharacter& Actor);
	bool Succeeds(int32 Roll, int32 Chance);
	EFOLDActionResult Check(AFOLDCharacter& Actor, const FFOLDActionRequest& Order,
		const FFOLDTargetRule& Rule, FFOLDActionPreview& View);
	EFOLDActionResult Apply(AFOLDCharacter& Actor, const FFOLDActionRequest& Order,
		const FFOLDTargetRule& Rule, const FFOLDActionPreview& View);
}
