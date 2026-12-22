#include "Core/GameTimeSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Core/FOLDPlayModeSubsystem.h"

void UGameTimeSubsystem::StartCombat(AFOLDCharacter* InstigatorCharacter, AFOLDCharacter* Opponent)
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !IsValid(InstigatorCharacter) || !IsValid(Opponent) || InstigatorCharacter == Opponent
		|| InstigatorCharacter->GetWorld() != World || Opponent->GetWorld() != World) return;
	if (auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>()) Modes->SetMode(EFOLDPlayMode::Combat);
}

void UGameTimeSubsystem::EndCombat()
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (auto* Modes = World ? World->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr)
		Modes->SetMode(EFOLDPlayMode::Exploration);
}
