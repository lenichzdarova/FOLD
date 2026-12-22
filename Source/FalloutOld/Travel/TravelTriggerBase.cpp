#include "Travel/TravelTriggerBase.h"
#include "Core/FOLDActorRefSubsystem.h"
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
	if (OtherActor == UFOLDStatics::GetPlayerCharacter(GetWorld()))
	{
		FString Options = CreateLevelOpenOptions();
		UGameInstance* GameInstance = World->GetGameInstance();
		ULevelTransitionSubsystem* TransitionSubsystem = GameInstance->GetSubsystem<ULevelTransitionSubsystem>();
		TransitionSubsystem->RequestTransitionToGameLevel(MapToLoad, TargetedSpawnZone, true, Options);
	}
}

FString ATravelTriggerBase::CreateLevelOpenOptions()
{
	return TargetedSpawnZone.ToString();
}

void ATravelTriggerBase::SetActive(bool bActive)
{

}
