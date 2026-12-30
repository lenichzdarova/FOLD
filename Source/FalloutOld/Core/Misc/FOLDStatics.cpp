#include "Core/Misc/FOLDStatics.h"
#include "Engine/World.h"
#include "Character/FOLDCharacterInstance.h"
#include "Entities/FOLDEntity.h"
#include "GameplayActors/FOLDCharacter.h"
#include "UObject/Package.h"

#include "Core/FOLDActorRefSubsystem.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDCampaignSubsystem.h"
#include "Engine/GameInstance.h"
#include "Core/Misc/FOLDParty.h"

FName UFOLDStatics::GetMapPackage(const UWorld& World)
{
	return FName(*UWorld::RemovePIEPrefix(World.GetOutermost()->GetName(), nullptr));
}

FName UFOLDStatics::GetMapPackage(const TSoftObjectPtr<UWorld>& Map)
{
	// A soft reference to a previously visited world may already point at its PIE copy.
	return FName(*UWorld::RemovePIEPrefix(Map.ToSoftObjectPath().GetLongPackageName(), nullptr));
}

AActor* UFOLDStatics::GetPlayerCharacter(UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) return nullptr;
	UFOLDActorRefSubsystem* RefSubsystem = World->GetSubsystem<UFOLDActorRefSubsystem>();
	return RefSubsystem ? RefSubsystem->GetActorByTag(FOLDTags::Player) : nullptr;
}

UFOLDParty* UFOLDStatics::GetPlayerParty(UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const auto* Manager = UFOLDExperienceManagerComponent::Find(World);
	if (Manager && Manager->GetExperience() && !Manager->GetExperience()->bUseCampaign) return nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	const auto* Campaign = GameInstance ? GameInstance->GetSubsystem<UFOLDCampaignSubsystem>() : nullptr;
	return Campaign ? Campaign->GetPlayerParty() : nullptr;
}

AFOLDCharacter* UFOLDStatics::PartyActor(UObject* Context, FGuid ID)
{
	auto* World = Context ? Context->GetWorld() : nullptr;
	auto* Registry = World ? UGameInstance::GetSubsystem<UFOLDEntitySubsystem>(World->GetGameInstance()) : nullptr;
	const auto* Instance = Registry && ID.IsValid() ? Registry->FindCharacter(ID) : nullptr;
	auto* Actor = Instance ? Cast<AFOLDCharacter>(Instance->GetRepresentation()) : nullptr;
	return IsValid(Actor) && Actor->GetWorld() == World && !Actor->IsActorBeingDestroyed() ? Actor : nullptr;
}

bool UFOLDStatics::CanLead(const AFOLDCharacter* Actor)
{
	return IsValid(Actor) && !Actor->Health->bDead && !Actor->Combat->Severity(EFOLDConditionType::Unconscious);
}

void UFOLDStatics::RefreshAvailability(UWorld& World)
{
	auto* Party = GetPlayerParty(&World);
	if (!Party) return;
	TSet<FGuid> Blocked;
	for (FGuid ID : Party->GetMembers())
		if (!CanLead(PartyActor(&World, ID))) Blocked.Add(ID);
	Party->UpdateUnavailable(MoveTemp(Blocked));
}
