#include "Combat/FOLDEncounterRoster.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/Experience/FOLDExperienceDefinition.h"

#include "GameplayActors/FOLDCharacter.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/Misc/FOLDParty.h"
#include "Character/FOLDCharacterInstance.h"
#include "Engine/GameInstance.h"

const UFOLDEncounterRoster& UFOLDEncounterRoster::ForWorld(const UWorld* World)
{
	const auto* Manager = UFOLDExperienceManagerComponent::Find(World);
	const auto* Experience = Manager ? Manager->GetExperience() : nullptr;
	return Experience && IsValid(Experience->EncounterRoster.Get())
		? *Experience->EncounterRoster.Get() : *GetDefault<UFOLDEncounterRoster>();
}

bool UFOLDEncounterRoster::ResolveTeams_Implementation(AFOLDCharacter* Instigator, AFOLDCharacter* Opponent,
	TArray<AFOLDCharacter*>& Allies, TArray<AFOLDCharacter*>& Opponents) const
{
	Allies.Reset();
	Opponents.Reset();
	if (!IsValid(Instigator) || !IsValid(Opponent) || Instigator == Opponent) return false;
	if (!Instigator->GetWorld() || Instigator->GetWorld() != Opponent->GetWorld()) return false;
	const auto* Party = UFOLDStatics::GetPlayerParty(Instigator);
	const auto* Source = Instigator->GetEntityInstance();
	const auto* Target = Opponent->GetEntityInstance();
	if (!Source || !Target) return false;
	const bool bPartyAttack = Party && Party->ContainsMember(Source->GetInstanceID());
	if (Party && Party->ContainsMember(Target->GetInstanceID())) return false;
	Allies.Add(Instigator);
	if (bIncludeCompanions && bPartyAttack)
	{
		auto* Registry = Instigator->GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
		for (auto ID : Party->GetMembers())
		{
			auto* Instance = Registry ? Registry->FindCharacter(ID) : nullptr;
			auto* Member = Instance ? Cast<AFOLDCharacter>(Instance->GetRepresentation()) : nullptr;
			if (IsValid(Member) && Member != Instigator && !Member->Health->bDead && Member->GetWorld() == Instigator->GetWorld())
				Allies.Add(Member);
		}
	}
	Opponents.Add(Opponent);
	return true;
}
