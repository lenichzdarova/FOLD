#include "World/FOLDCommunity.h"

#include "Actions/FOLDActionComponent.h"
#include "AIController.h"
#include "Character/FOLDCharacterInstance.h"
#include "Contracts/FOLDInteractionView.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/Misc/FOLDParty.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationPath.h"
#include "Components/PrimitiveComponent.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "Travel/LevelTransitionSubsystem.h"

namespace
{
	// Query the AI's accepted path once. Dynamic doors can block a baked navigation corridor.
	bool BlockedPath(AAIController& AI, AFOLDCharacter& Actor)
	{
		auto* Following = AI.GetPathFollowingComponent();
		const auto Path = Following ? Following->GetPath() : nullptr;
		const auto* Body = Cast<UPrimitiveComponent>(Actor.GetRootComponent());
		if (!Path || !Body) return false;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FOLDMarchDoor),false,&Actor);
		FCollisionResponseParams Response(Body->GetCollisionResponseToChannels());
		Response.CollisionResponse.SetResponse(ECC_Pawn,ECR_Ignore);
		const auto& Nodes = Path->GetPathPoints();
		FVector Previous = Actor.GetActorLocation();
		for (int32 I=Following->GetNextPathIndex(); I<Nodes.Num(); ++I)
		{
			const FVector End = Nodes[I].Location + FVector(0.,0.,Actor.GetSimpleCollisionHalfHeight());
			if (Actor.GetWorld()->LineTraceTestByChannel(Previous,End,Body->GetCollisionObjectType(),Params,Response))
				return true;
			Previous = End;
		}
		return false;
	}
}

FVector UFOLDMarchSettings::Offset(EFOLDFormation Form, int32 Index, const FVector& Forward, float Clearance) const
{
	const auto* Slots = Form == EFOLDFormation::Wedge ? &Wedge : Form == EFOLDFormation::Line ? &Line :
		Form == EFOLDFormation::Spread ? &Spread : nullptr;
	if (!Slots || !Slots->IsValidIndex(Index) || (*Slots)[Index].ContainsNaN())
		return -Forward * (Index + 1) * FMath::Max(ColumnSpacing, Clearance);
	const auto& Point = (*Slots)[Index];
	return (Forward * Point.X + FVector(-Forward.Y, Forward.X, 0.) * Point.Y) * FMath::Max(Spacing, Clearance);
}

bool UFOLDMarchSettings::NeedsMove(const FVector& Feet, const FVector& Target) const
{
	return FVector::Dist2D(Feet,Target) > FMath::Max(1.f,StopRadius);
}

void UFOLDCommunity::FRoute::Stop()
{
	const FGuid Old = Request;
	Request.Invalidate();
	if (Old.IsValid() && Actor.IsValid() && Actor->Actions->GetActiveID() == Old)
		Actor->Actions->CancelActive();
}

void UFOLDCommunity::OrderChanged()
{
	const auto* Party = BoundParty.Get();
	for (auto It = Routes.CreateIterator(); It; ++It)
	{
		const auto* Group = Party ? Party->GetOrder().Find(It.Key()) : nullptr;
		if (Group && Group->Leader == It.Value().Leader && UFOLDStatics::CanLead(It.Value().Actor.Get())) continue;
		It.Value().Stop();
		It.RemoveCurrent();
	}
	for (auto It = Anchors.CreateIterator(); It; ++It)
	{
		const auto* Group = Party ? Party->GetOrder().Find(It.Key()) : nullptr;
		if (!Group || It.Key() != Group->Leader || Group->Members.Num() < 2) It.RemoveCurrent();
		else if (Group->Members != It.Value().Members || Group->Formation != It.Value().Formation) It.Value().bDirty = true;
	}
}

void UFOLDCommunity::PassageChanged()
{
	for (const auto& Pair : Routes)
	{
		const auto& Route = Pair.Value;
		auto* Anchor = Anchors.Find(Route.Leader);
		if (!Anchor || Anchor->bDirty) continue;
		const auto* Actor = Route.Actor.Get();
		const bool bMoving = Actor && Route.Request.IsValid() && Actor->Actions->GetActiveID() == Route.Request;
		Anchor->bDirty = bMoving || Route.bStranded || Route.Failures > 0;
	}
}

bool UFOLDCommunity::IsStranded(const AFOLDCharacter& Actor) const
{
	const auto* Data = Actor.GetEntityInstance();
	const auto* Route = Data ? Routes.Find(Data->GetInstanceID()) : nullptr;
	return Route && Route->bStranded;
}

void UFOLDCommunity::March()
{
	auto* World = GetWorld();
	auto* Party = UFOLDStatics::GetPlayerParty(World);
	if (BoundParty.Get() != Party)
	{
		if (BoundParty.IsValid()) BoundParty->Changed.RemoveAll(this);
		BoundParty = nullptr;
		OrderChanged();
		BoundParty = Party;
		if (Party) Party->Changed.AddUObject(this,&ThisClass::OrderChanged);
	}
	if (!Party || Party->GetOrder().Groups.IsEmpty()) return;
	const auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>();
	auto* GI = World->GetGameInstance();
	if (!GI) return;
	const auto* Travel = GI->GetSubsystem<ULevelTransitionSubsystem>();
	const auto* Saves = GI->GetSubsystem<UPersistentDataSubsystem>();
	if (!Modes || Modes->IsInCombat() || Modes->IsChangingMode() || (Travel && Travel->HasPendingTravel())
		|| (Saves && Saves->IsBusy()) || UFOLDDialogueSubsystem::IsTalking(World) || IFOLDInteractionView::BlocksCommands(World))
	{
		PassageChanged();
		for (auto& Pair : Routes) Pair.Value.Stop();
		return;
	}
	UFOLDStatics::RefreshAvailability(*World);
	const auto Order = Party->GetOrder();
	TArray<FVector> Taken;
	for (const auto& Group : Order.Groups)
	{
		if (Group.Members.Num() < 2) continue;
		auto* Leader = UFOLDStatics::PartyActor(this,Group.Leader);
		if (UFOLDStatics::CanLead(Leader)) Follow(Group,*Leader,Taken);
	}

	// A stationary neighbour may seal the next segment against another capsule.
	// Yield only the follower on the segment. Never displace a leader or a solo player.
	for (const auto& Group : Order.Groups)
	{
		auto* Leader = UFOLDStatics::PartyActor(this,Group.Leader);
		auto* Driver = Leader ? Cast<AAIController>(Leader->GetController()) : nullptr;
		if (!Driver || Driver->GetMoveStatus() != EPathFollowingStatus::Moving) continue;
		const FVector Start = Leader->GetNavAgentLocation();
		const FVector Ahead = (Driver->GetImmediateMoveDestination()-Start).GetSafeNormal2D();
		const FVector Side(-Ahead.Y,Ahead.X,0.);
		for (auto& Pair : Routes)
		{
			auto& Route = Pair.Value;
			auto* Actor = Route.Actor.Get();
			if (!Actor || Actor->Actions->GetActiveID().IsValid() || !UFOLDStatics::CanLead(Actor)) continue;
			auto* AI = Cast<AAIController>(Actor->GetController());
			if (!AI) continue;
			const FVector Feet = Actor->GetNavAgentLocation();
			const float Gap = Actor->GetSimpleCollisionRadius()+Leader->GetSimpleCollisionRadius()+12.f;
			const double Along = FVector::DotProduct(Feet-Start,Ahead);
			const double Across = FVector::DotProduct(Feet-Start,Side);
			if (Along < 0. || Along > 2.3*Gap || FMath::Abs(Across) >= Gap
				|| FMath::Abs(Feet.Z-Start.Z)>Gap) continue;
			const auto* Nav = World->GetSubsystem<UFOLDNavigationSubsystem>();
			if (!Nav) continue;
			const double Sign = Across < 0. ? -1. : 1.;
			FVector Goal;
#if WITH_DEV_AUTOMATION_TESTS
			++SlotChecks;
#endif
			if (!Nav->FormationSlot(*AI,Feet,Feet+Side*(Sign*Gap*1.35),Goal,true)) continue;
			if (Taken.ContainsByPredicate([&](const FVector& Point) { return FVector::Dist2D(Point,Goal)<Gap; })) continue;
			Taken.Add(Goal);
			Route.Destination = Goal;
			Route.bHasGoal = true;
			Route.bDetour = Route.bStranded = false;
			Route.bCheckPath = true;
			Route.IdleSamples = Route.Failures = 0;
			Route.Sample = Feet;
			FFOLDActionRequest Move;
			Move.ActionTag = FOLDTags::MoveToLocation;
			Move.Hit.Location = Goal;
			Route.Request = Actor->Actions->Submit(Move);
#if WITH_DEV_AUTOMATION_TESTS
			++MarchCommands;
#endif
		}
	}
}

void UFOLDCommunity::Follow(const FFOLDSubgroup& Group, AFOLDCharacter& Leader, TArray<FVector>& Taken)
{
	const auto* Settings = GetDefault<UFOLDMarchSettings>();
	const auto* Nav = GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>();
	if (!Nav) return;
	auto& Anchor = Anchors.FindOrAdd(Group.Leader);
	const FVector Origin = Leader.GetNavAgentLocation();
	const bool bFirst = Anchor.Members.IsEmpty();
	const bool bAdvanced = !bFirst && Settings->NeedsMove(Origin,Anchor.Origin);
	const bool bReset = bFirst || bAdvanced || Anchor.bDirty || Anchor.Members != Group.Members || Anchor.Formation != Group.Formation;
	if (bFirst) Anchor.Heading = Leader.GetActorForwardVector().GetSafeNormal2D();
	if (bAdvanced) Anchor.Heading = (Origin-Anchor.Origin).GetSafeNormal2D();
	if (bReset)
	{
		Anchor.Members = Group.Members;
		Anchor.Formation = Group.Formation;
		Anchor.Origin = Origin;
		Anchor.bDirty = false;
	}
	const float Clearance = 2.f * Leader.GetSimpleCollisionRadius() + 16.f;
	TArray<FGuid,TInlineAllocator<5>> Followers;
	for (FGuid ID : Group.Members)
	{
		if (ID == Group.Leader) continue;
		auto* Actor = UFOLDStatics::PartyActor(this,ID);
		if (!UFOLDStatics::CanLead(Actor)) continue;
		auto& Route = Routes.FindOrAdd(ID);
		Route.Actor = Actor;
		Route.Leader = Group.Leader;
		Followers.Add(ID);
	}
	auto Project = [&](AFOLDCharacter& Actor, EFOLDFormation Form, int32 Rank, FVector& Goal, bool bOccupied)
	{
		auto* AI = Cast<AAIController>(Actor.GetController());
		const auto Offset = Settings->Offset(Form, Rank, Anchor.Heading,
			FMath::Max(Clearance,2.f * Actor.GetSimpleCollisionRadius() + 16.f));
#if WITH_DEV_AUTOMATION_TESTS
		++SlotChecks;
#endif
		return AI && Nav->FormationSlot(*AI,Anchor.Origin,Anchor.Origin+Offset,Goal,bOccupied);
	};
	if (bReset)
	{
		Anchor.bColumn = false;
		for (int32 I=0; I<Followers.Num() && Group.Formation != EFOLDFormation::Column; ++I)
		{
			FVector Slot;
			if (Project(*Routes.FindChecked(Followers[I]).Actor.Get(), Group.Formation, I, Slot, false)) continue;
			Anchor.bColumn = true;
			break;
		}
	}
	for (int32 I=0; I<Followers.Num(); ++I)
	{
		auto& Route = Routes.FindChecked(Followers[I]);
		auto* Actor = Route.Actor.Get();
		if (!Actor) continue;
		const FGuid Active = Actor->Actions->GetActiveID();
		if (Active.IsValid() && Active != Route.Request) continue;
		const FVector Feet = Actor->GetNavAgentLocation();
		auto* AI = Cast<AAIController>(Actor->GetController());
		if (!AI) continue;
		if (bReset)
		{
			Route.Failures = 0;
			Route.bStranded = false;
			Route.bCheckPath = true;
		}
		else if (Route.bStranded) continue;

		if (Active.IsValid() && Route.bCheckPath)
		{
			Route.bCheckPath = false;
			if (BlockedPath(*AI,*Actor))
			{
				Route.Stop();
				Route.bStranded = true;
				continue;
			}
		}
		if (!bReset && Active.IsValid())
		{
			Route.IdleSamples = FVector::Dist2D(Feet,Route.Sample) < 12. ? Route.IdleSamples+1 : 0;
			Route.Sample = Feet;
			if (Route.IdleSamples < 3)
			{
				Taken.Add(Route.Destination);
				continue;
			}
			Route.Stop();
		}
		if (!bReset && Route.bHasGoal && !Route.bDetour && !Settings->NeedsMove(Feet,Route.Destination))
		{
			Route.Failures = 0;
			Taken.Add(Route.Destination);
			continue;
		}
		if (!bReset && !Route.bDetour && ++Route.Failures > 2)
		{
			Route.bStranded = true;
			continue;
		}

		// Choose a clear slot. In a pinch wait behind the last member, never bypass a wall.
		const auto Form = Anchor.bColumn ? EFOLDFormation::Column : Group.Formation;
		FVector Destination;
		bool bFound = false;
		for (int32 Try=0; Try<3 && !bFound; ++Try)
		{
			const int32 Rank = Try == 0 ? I : I + Try - int32(Form != EFOLDFormation::Column);
			if (!Project(*Actor,Try == 0 ? Form : EFOLDFormation::Column,Rank,Destination,true)) continue;
			if (FVector::Dist2D(Destination,Origin) < Clearance) continue;
			bFound = !Taken.ContainsByPredicate([&](const FVector& Other)
				{ return FVector::Dist2D(Other,Destination) < Clearance; });
		}
		if (!bFound)
		{
			Route.Stop();
			Route.bHasGoal = Route.bDetour = false;
			Route.Failures = FMath::Max(Route.Failures,1);
			continue;
		}
		Taken.Add(Destination);
		if (Route.Request.IsValid() && Active == Route.Request && !Settings->NeedsMove(Route.Destination,Destination)) continue;
		Route.Stop();
		const bool bTrySide = !Route.bDetour && Route.Failures > 0;
		Route.bDetour = false;
		Route.bHasGoal = true;
		Route.Destination = Destination;
		if (!Settings->NeedsMove(Feet,Destination))
		{
			Route.Failures = 0;
			continue;
		}
		if (bTrySide)
		{
			// A temporary sidestep avoids pushing a stationary neighbour out of its slot.
			const FVector ToGoal = (Destination-Feet).GetSafeNormal2D();
			const FVector Side(-ToGoal.Y,ToGoal.X,0.);
			const float Sign = Route.Failures == 1 ? 1.f : -1.f;
			for (float Scale : { Sign,-Sign })
			{
				FVector Point;
#if WITH_DEV_AUTOMATION_TESTS
				++SlotChecks;
#endif
				if (!Nav->FormationSlot(*AI,Feet,Feet+Side*Clearance*1.35*Scale,Point,true)) continue;
				if (Taken.ContainsByPredicate([&](const FVector& Other) { return FVector::Dist2D(Other,Point) < Clearance; })) continue;
				Destination = Point;
				Route.bDetour = true;
				break;
			}
		}
		Route.bCheckPath = true;
		Route.IdleSamples = 0;
		Route.Sample = Feet;
		FFOLDActionRequest Move;
		Move.ActionTag = FOLDTags::MoveToLocation;
		Move.Hit.Location = Destination;
		Route.Request = Actor->Actions->Submit(Move);
#if WITH_DEV_AUTOMATION_TESTS
		++MarchCommands;
#endif
	}
}
