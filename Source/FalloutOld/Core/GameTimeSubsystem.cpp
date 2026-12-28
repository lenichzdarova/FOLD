#include "Core/GameTimeSubsystem.h"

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
	const auto* First = InstigatorCharacter->CharacterExtension->GetCharacterInstance();
	const auto* Second = Opponent->CharacterExtension->GetCharacterInstance();
	if (!Encounter || !First || !Second) return;

	const bool bFirstInParty = Party && Party->ContainsMember(First->GetInstanceID());
	const bool bSecondInParty = Party && Party->ContainsMember(Second->GetInstanceID());
	if (bFirstInParty && bSecondInParty) return;
	if (bSecondInParty) Encounter->TryStart({ Opponent }, { InstigatorCharacter }, [] { return true; }, InstigatorCharacter);
	else Encounter->Start({ InstigatorCharacter }, { Opponent });
}

void UGameTimeSubsystem::EndCombat()
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (auto* Modes = World ? World->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr)
		Modes->SetMode(EFOLDPlayMode::Exploration);
}
