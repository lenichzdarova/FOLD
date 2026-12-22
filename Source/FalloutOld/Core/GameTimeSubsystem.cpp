#include "Core/GameTimeSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Navigation/FOLDNavigationSubsystem.h"

void UGameTimeSubsystem::StartCombat(AFOLDCharacter* InstigatorCharacter, AFOLDCharacter* Opponent)
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !IsValid(InstigatorCharacter) || !IsValid(Opponent) || InstigatorCharacter == Opponent
		|| InstigatorCharacter->GetWorld() != World || Opponent->GetWorld() != World) return;
	if (auto* Navigation = World->GetSubsystem<UFOLDNavigationSubsystem>()) Navigation->SetCombatMode(true);
}

void UGameTimeSubsystem::EndCombat()
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (auto* Navigation = World ? World->GetSubsystem<UFOLDNavigationSubsystem>() : nullptr)
		Navigation->SetCombatMode(false);
}
