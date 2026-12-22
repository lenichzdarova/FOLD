#include "Mechanics/Skills/SkillListComponent.h"

USkillListComponent::USkillListComponent()
{
	//первичная инициализация через дата ассет. !!! Не учитывает, если скиллист изменился!!!
	if (Config)
	{

	}
}

USkill* USkillListComponent::GetSkill(FGameplayTag SkillTag)
{
	return Skills.FindRef(SkillTag);
}
