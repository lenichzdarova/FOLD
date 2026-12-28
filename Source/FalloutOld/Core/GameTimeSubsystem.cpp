#include "Core/GameTimeSubsystem.h"
#include "Combat/FOLDEncounterRoster.h"

#include "Engine/GameInstance.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "Character/FOLDCharacterInstance.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Core/FOLDPlayModeSubsystem.h"

void UGameTimeSubsystem::StartCombat(AFOLDCharacter* InstigatorCharacter, AFOLDCharacter* Opponent)
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !IsValid(InstigatorCharacter) || !IsValid(Opponent) || InstigatorCharacter == Opponent
		|| InstigatorCharacter->GetWorld() != World || Opponent->GetWorld() != World) return;
	auto* Encounter = World->GetSubsystem<UFOLDCombatSubsystem>();
	const auto* Party = UFOLDStatics::GetPlayerParty(World);
	const auto* Target = Opponent->GetEntityInstance();
	if (!Encounter || !Target) return;

	// The roster expects the player side first. Initiative still belongs to the attacker.
	const bool bDefending = Party && Party->ContainsMember(Target->GetInstanceID());
	TArray<AFOLDCharacter*> Allies, Opponents;
	if (UFOLDEncounterRoster::ForWorld(World).ResolveTeams(
		bDefending ? Opponent : InstigatorCharacter, bDefending ? InstigatorCharacter : Opponent, Allies, Opponents))
	{
		Encounter->TryStart(Allies, Opponents, [] { return true; }, InstigatorCharacter);
	}
}

void UGameTimeSubsystem::EndCombat()
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (auto* Modes = World ? World->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr)
		Modes->SetMode(EFOLDPlayMode::Exploration);
}
