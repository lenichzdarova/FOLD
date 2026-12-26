#include "Travel/TravelTriggerBase.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "Travel/LevelTransitionSubsystem.h"
#include "Core/Misc/FOLDStatics.h"

ATravelTriggerBase::ATravelTriggerBase()
{

	PrimaryActorTick.bCanEverTick = false;
	IDComponent = CreateDefaultSubobject<UFOLDIdentityComponent>(TEXT("IDComponent"));
}

void ATravelTriggerBase::NotifyActorBeginOverlap(AActor* OtherActor)
{
	Super::NotifyActorBeginOverlap(OtherActor);

	UWorld* World = GetWorld();
	if (!bTravelEnabled || !World || !IsValid(OtherActor) || OtherActor != UFOLDStatics::GetPlayerCharacter(World)) return;
	auto* Instance = World->GetGameInstance();
	if (auto* Travel = Instance ? Instance->GetSubsystem<ULevelTransitionSubsystem>() : nullptr)
	{
		Travel->RequestTransitionToGameLevel(MapToLoad, TargetedSpawnZone, true, CreateLevelOpenOptions());
	}
}

FString ATravelTriggerBase::CreateLevelOpenOptions()
{
	return TargetedSpawnZone.ToString();
}

void ATravelTriggerBase::SetActive(bool bActive)
{
	bTravelEnabled = bActive;
}
