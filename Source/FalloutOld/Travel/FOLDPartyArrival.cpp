#include "Travel/FOLDPartyArrival.h"

#include "Components/SceneComponent.h"
#include "Core/FOLDLog.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "CollisionShape.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Character.h"
#include "NavigationSystem.h"
#include "World/FOLDCommunity.h"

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
	// Restoration precedes BeginPlay. Resolve actors by identity instead of relying on the live registry.
	TArray<ACharacter*> Actors;
	Actors.SetNumZeroed(Members.Num());
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		const auto* Identity = It->FindComponentByClass<UFOLDIdentityComponent>();
		const int32 Index = Identity ? Members.IndexOfByKey(Identity->GetID()) : INDEX_NONE;
		if (Index != INDEX_NONE) Actors[Index] = *It;
	}
	auto* Community = GetWorld()->GetSubsystem<UFOLDCommunity>();
	TArray<FVector> Occupied;
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	for (int32 Index = 0; Index < Actors.Num(); ++Index)
	{
		auto* Actor = Actors[Index];
		const auto* Body = Actor ? Cast<UPrimitiveComponent>(Actor->GetRootComponent()) : nullptr;
		if (!Body)
		{
			UE_LOG(LogFOLDWorld, Warning, TEXT("Missing traveller %d for %s"),Index,*GetName());
			continue;
		}
		float Radius = 0.f, Half = 0.f;
		Actor->GetSimpleCollisionCylinder(Radius,Half);
		const double Separation = 2.*Radius+10.;
		const auto Shape = FCollisionShape::MakeCapsule(Radius,Half);
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(FOLDArrival),false,Actor);
		auto Place = [&](FVector Offset)
		{
			FVector Goal = GetActorTransform().TransformPosition(Offset);
			if (Goal.ContainsNaN()) return false;
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, Goal+FVector(0,0,45),Goal-FVector(0,0,Half+60),
				ECC_Visibility, Params) || Hit.ImpactNormal.Z < .75f || FMath::Abs(Hit.ImpactPoint.Z+Half-Goal.Z) > 48.) return false;
			Goal.Z = Hit.ImpactPoint.Z + Half + 2.;
			if (Occupied.ContainsByPredicate([&](const FVector& Other) { return FVector::Dist2D(Other,Goal) < Separation; }))
				return false;
			if (GetWorld()->OverlapBlockingTestByChannel(Goal,FQuat::Identity,Body->GetCollisionObjectType(), Shape,
				Params,FCollisionResponseParams(Body->GetCollisionResponseToChannels()))) return false;
			if (Nav && Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate))
			{
				FNavLocation Location;
				if (!Nav->ProjectPointToNavigation(Hit.ImpactPoint, Location, FVector(20,20,45))
					|| FVector::Dist2D(Location.Location,Hit.ImpactPoint)>15.) return false;
			}
			if (!Actor->TeleportTo(Goal,GetActorRotation(),false,false)) return false;
			Occupied.Add(Actor->GetActorLocation());
			if (Community) Community->RegisterArrival(Members[Index], Actor->GetNavAgentLocation());
			return true;
		};
		const FVector* Slot = Index && CompanionOffsets.IsValidIndex(Index-1) ? &CompanionOffsets[Index-1] : nullptr;
		if ((!Index || Slot) && Place(Slot ? *Slot : FVector::ZeroVector)) continue;

		// Prefer a nearby point on the arrival side. Never cross the wall behind an entrance.
		bool bPlaced = false;
		for (int32 Row=0; Row<=3 && !bPlaced; ++Row)
			for (int32 Side : {0,-1,1,-2,2,-3,3})
			{
				const FVector Offset(Separation*Row,Separation*Side,0.);
				const FVector Goal = GetActorTransform().TransformPosition(Offset);
				if (GetWorld()->LineTraceTestByChannel(GetActorLocation(),Goal,ECC_WorldStatic,Params)) continue;
				if (Place(Offset)) { bPlaced = true; break; }
			}
		if (!bPlaced)
			UE_LOG(LogFOLDWorld, Warning, TEXT("No safe arrival position for %d on %s"), Index, *GetName());
	}
}
