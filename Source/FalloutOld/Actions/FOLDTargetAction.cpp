#include "Actions/FOLDTargetAction.h"

#include "Actions/FOLDActionComponent.h"
#include "Character/FOLDCharacterInstance.h"
#include "GameplayActors/FOLDCharacter.h"
#include "World/FOLDWorldObjects.h"

const FFOLDTargetRule* UFOLDTargetSettings::Find(FGameplayTag Tag)
{
	return GetDefault<UFOLDTargetSettings>()->Skills.FindByPredicate([Tag](const auto& Rule) { return Rule.Action == Tag; });
}

bool FFOLDTargetRule::Supports(AActor* Target) const
{
	const auto* Door = Cast<AFOLDGate>(Target);
	return Door && !Door->IsOpen() && Door->BypassSkill == Action;
}

EFOLDActionResult FFOLDTargetRule::Check(AFOLDCharacter& Actor, const FFOLDActionRequest& Request, FFOLDActionPreview& View) const
{
	auto* Target = Request.Hit.GetActor();
	const auto* User = Actor.CharacterExtension->GetCharacterInstance();
	if (!User || !Supports(Target)) return EFOLDActionResult::InvalidTarget;
	const auto* Door = CastChecked<AFOLDGate>(Target);
	const int32 Rank = User->ReadStats().Skills.FindRef(Action);
	if (Rank < Door->Difficulty)
	{
		View.Reason = FString::Printf(TEXT("Нужен навык %d%%  ·  у вас %d%%"), Door->Difficulty, Rank);
		return EFOLDActionResult::RequirementsNotMet;
	}
	return Door->CanOpen(&Actor) ? EFOLDActionResult::Success : EFOLDActionResult::RequirementsNotMet;
}

EFOLDActionResult FFOLDTargetRule::Apply(AFOLDCharacter& Actor, const FFOLDActionRequest& Request, const FFOLDActionPreview& View) const
{
	auto* Door = CastChecked<AFOLDGate>(Request.Hit.GetActor());
	Door->SetDoorState(true);
	return EFOLDActionResult::Success;
}
