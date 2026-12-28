#include "Combat/FOLDEncounterRoster.h"

#include "GameplayActors/FOLDCharacter.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/Misc/FOLDParty.h"
#include "Character/FOLDCharacterInstance.h"
#include "Engine/GameInstance.h"

bool UFOLDEncounterRoster::ResolveTeams_Implementation(AFOLDCharacter* Instigator, AFOLDCharacter* Opponent,
	TArray<AFOLDCharacter*>& Allies, TArray<AFOLDCharacter*>& Opponents) const
{
	Allies.Reset();
	Opponents.Reset();
	if (!IsValid(Instigator) || !IsValid(Opponent) || Instigator == Opponent) return false;
	Allies.Add(Instigator);
	const auto* Party = bIncludeCompanions && Instigator->GetGameInstance() ? UFOLDStatics::GetPlayerParty(Instigator) : nullptr;
	const auto* Leader = Instigator->GetEntityInstance();
	if (Party && Leader && Party->ContainsMember(Leader->GetInstanceID()))
	{
		auto* Registry = Instigator->GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
		for (auto ID : Party->GetMembers())
		{
			auto* Instance = Registry ? Registry->FindCharacter(ID) : nullptr;
			auto* Member = Instance ? Cast<AFOLDCharacter>(Instance->GetRepresentation()) : nullptr;
			if (Member == Opponent) return false;
			if (IsValid(Member) && Member != Instigator && !Member->Health->bDead && Member->GetWorld() == Instigator->GetWorld())
				Allies.Add(Member);
		}
	}
	Opponents.Add(Opponent);
	return true;
}
