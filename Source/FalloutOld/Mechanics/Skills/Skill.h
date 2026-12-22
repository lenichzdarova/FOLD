#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Mechanics/Skills/SkillModificator.h"
#include "Mechanics/Skills/SkillData.h"
#include "UObject/Object.h"
#include "Skill.generated.h"

UCLASS(Blueprintable)
class  FALLOUTOLD_API USkill: public UObject
{
	GENERATED_BODY()

private:
	UPROPERTY(SaveGame)
	FSkillData SkillData;
	UPROPERTY()
	TSet<USkillModificator*> Modifiers;

public:
	UFUNCTION()
	FSkillData GetBaseSkillData() const { return SkillData; }
	UFUNCTION()
	void SetSkillData(const FSkillData& InSkillData )  {SkillData = InSkillData ;}
	UFUNCTION()
	FSkillData GetSkillData() const;
};
