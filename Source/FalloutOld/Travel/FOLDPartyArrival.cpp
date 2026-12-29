#include "Travel/FOLDPartyArrival.h"

#include "Components/SceneComponent.h"
#include "Core/FOLDLog.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "EngineUtils.h"

AFOLDPartyArrival::AFOLDPartyArrival()
{
	PrimaryActorTick.bCanEverTick = false;
	IDComponent = CreateDefaultSubobject<UFOLDIdentityComponent>(TEXT("IDComponent"));
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Entrance")));
}

void AFOLDPartyArrival::ConfigureEntrance(FGameplayTag InRoleTag)
{
	check(!HasActorBegunPlay());
	IDComponent->Tag = InRoleTag;
}

void AFOLDPartyArrival::PlaceParty()
{
	const auto* Party = UFOLDStatics::GetPlayerParty(GetWorld());
	if (!Party) return;
	const auto Members = Party->GetMembers();
	// World restoration runs before BeginPlay binds character representations.
	for (FActorIterator It(GetWorld()); It; ++It)
	{
		const auto* Identity = It->FindComponentByClass<UFOLDIdentityComponent>();
		if (!Identity) continue;
		const int32 Index = Members.IndexOfByKey(Identity->GetID());
		if (Index == INDEX_NONE) continue;
		if (Index > 0 && !CompanionOffsets.IsValidIndex(Index - 1))
		{
			UE_LOG(LogFOLDWorld, Warning, TEXT("Missing arrival slot %d on %s"), Index, *GetName());
			continue;
		}
		const FVector Goal = Index == 0 ? GetActorLocation()
			: GetActorTransform().TransformPosition(CompanionOffsets[Index - 1]);
		if (!It->TeleportTo(Goal, GetActorRotation(), false, false))
			UE_LOG(LogFOLDWorld, Warning, TEXT("Blocked arrival slot %d on %s"), Index, *GetName());
	}
}
