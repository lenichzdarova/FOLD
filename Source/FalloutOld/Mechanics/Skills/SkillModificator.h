#pragma once

#include "CoreMinimal.h"
#include "Mechanics/Skills/SkillData.h"
#include "SkillModificator.generated.h"

UCLASS(Abstract)
class FALLOUTOLD_API USkillModificator : public UObject
{
	GENERATED_BODY()

	public:
	UFUNCTION()
	virtual void ApplyModificator(FSkillData& InSkillData){};
};
