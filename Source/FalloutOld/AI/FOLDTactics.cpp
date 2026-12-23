#include "AI/FOLDTactics.h"

#include "AIController.h"
#include "Core/FOLDGameplayTags.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "Engine/World.h"

void UFOLDTactics::Act(AFOLDCharacter& Agent, const TArray<AFOLDCharacter*>& Candidates)
{
	auto* Controller = Cast<AAIController>(Agent.GetController());
	if (!Controller) return;
	auto& Last = Memory.FindOrAdd(&Agent);
	double Best = FMath::Square(2000.0);
	AFOLDCharacter* Visible = nullptr;
	for (auto* Candidate : Candidates)
	{
		const double Distance = Agent.GetSquaredDistanceTo(Candidate);
		if (Distance < Best && Controller->LineOfSightTo(Candidate))
		{
			Visible = Candidate;
			Best = Distance;
		}
	}

	FFOLDActionRequest Command;
	if (Visible)
	{
		Last.Position = Visible->GetActorLocation();
		Last.TurnsLeft = 2;
		Command.ActionTag = FOLDTags::Attack;
		Command.Hit = FHitResult(Visible, nullptr, Last.Position, FVector::UpVector);
		if (Agent.Actions->Evaluate(Command) == EFOLDActionResult::Success)
		{
			Agent.Actions->Submit(Command);
			return;
		}
	}
	else if (Last.TurnsLeft > 0) --Last.TurnsLeft;
	else return;

	const auto* Nav = Agent.GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>();
	if (!Nav) return;
	const auto Origin = Agent.GetActorLocation();
	const auto Direction = (Last.Position - Origin).GetSafeNormal2D();
	Command.ActionTag = FOLDTags::MoveToLocation;
	Command.Hit = FHitResult();
	Command.Hit.Location = Origin + Direction * Nav->GetCellSize();
	if (Agent.Actions->Evaluate(Command) == EFOLDActionResult::Success) Agent.Actions->Submit(Command);
}
