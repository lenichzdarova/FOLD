#include "World/FOLDCommunity.h"
#include "Core/FOLDCampaignSettings.h"
#include "Travel/LevelTransitionSubsystem.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "Actions/FOLDActionComponent.h"

#include "AIController.h"
#include "Character/FOLDCharacterInstance.h"
#include "Character/FOLDCharacterFeatures.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Core/Misc/FOLDParty.h"
#include "Core/Misc/FOLDStatics.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Contracts/FOLDInteractionView.h"
#include "World/FOLDWorldState.h"

namespace
{
	FGameplayTag FactionOf(const AFOLDCharacter& Actor)
	{
		const auto* Instance = Actor.GetEntityInstance();
		const auto* Type = Instance ? Cast<UFOLDCharacterDefinition>(Instance->GetDefinition()) : nullptr;
		return Type ? Type->Faction : FGameplayTag();
	}
}

const UFOLDCommunityFragment* UFOLDCommunityFragment::Find(const AFOLDCharacter& Actor)
{
	const auto* Instance = Actor.GetEntityInstance();
	const auto* Type = Instance ? Instance->GetDefinition() : nullptr;
	return Type ? Cast<UFOLDCommunityFragment>(Type->FindFragment(StaticClass())) : nullptr;
}

const FFOLDShift* UFOLDCommunityFragment::Shift(int64 Minutes) const
{
	const int32 Hour = int32((Minutes / 60) % 24);
	return Schedule.FindByPredicate([Hour](const FFOLDShift& Entry) { return Entry.Covers(Hour); });
}

bool UFOLDCommunityFragment::GetFollowGoal(const ACharacter& Leader, const FVector& FollowerFeet, FVector& OutGoal) const
{
	const FVector Feet = Leader.GetNavAgentLocation();
	if (!FMath::IsFinite(FollowRange) || FollowRange <= 0.f
		|| FVector::Dist2D(Feet, FollowerFeet) <= FollowRange) return false;
	const FVector Goal = Feet - Leader.GetActorForwardVector().GetSafeNormal2D() * FollowRange;
	if (FVector::Dist2D(Goal, FollowerFeet) < FollowRange * 0.5f) return false;
	OutGoal = Goal;
	return true;
}

void UFOLDCommunity::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const float SecondsPerMinute = GetDefault<UFOLDCampaignSettings>()->SecondsPerMinute;
	if (FMath::IsFinite(SecondsPerMinute) && SecondsPerMinute > 0.f)
		InWorld.GetTimerManager().SetTimer(Clock, this, &ThisClass::Pulse, SecondsPerMinute, true);
}

void UFOLDCommunity::Deinitialize()
{
	GetWorld()->GetTimerManager().ClearTimer(Clock);
	Homes.Reset();
	Super::Deinitialize();
}

void UFOLDCommunity::RecordDeath(const AFOLDCharacter& Actor)
{
	const auto* Profile = UFOLDCommunityFragment::Find(Actor);
	if (!Profile || !Profile->DeathFact.IsValid()) return;
	auto* State = UGameInstance::GetSubsystem<UFOLDWorldStateSubsystem>(GetWorld()->GetGameInstance());
	if (!State || State->HasFact(Profile->DeathFact)) return;
	FFOLDConsequence Death;
	Death.Add.AddTag(Profile->DeathFact);
	State->Apply(Death);
}

void UFOLDCommunity::Register(AFOLDCharacter& Actor)
{
	if (UFOLDCommunityFragment::Find(Actor))
	{
		auto* Instance = Actor.CharacterExtension->GetCharacterInstance();
		if (!Instance) return;
		auto& Snapshot = Instance->Snapshot;
		if (!Snapshot.bHasHome)
		{
			Snapshot.Home = Actor.GetActorLocation();
			Snapshot.bHasHome = true;
		}
		// Slots store the actor origin. Move requests use the floor under the capsule.
		if (Actor.Health->bDead) RecordDeath(Actor);
		Homes.Add(&Actor, Snapshot.Home + (Actor.GetNavAgentLocation() - Actor.GetActorLocation()));
	}
}

bool UFOLDCommunity::CanSee(const AFOLDCharacter& Witness, const AFOLDCharacter& Other, float Radius) const
{
	auto* Controller = Cast<AAIController>(Witness.GetController());
	return &Witness != &Other && !Witness.Health->bDead && !Witness.Combat->Severity(EFOLDConditionType::Unconscious)
		&& !Witness.Combat->Severity(EFOLDConditionType::Blind) && Witness.GetDistanceTo(&Other) <= Radius
		&& Controller && Controller->LineOfSightTo(&Other);
}

bool UFOLDCommunity::IsCompanion(const AFOLDCharacter& Actor) const
{
	const auto* Party = UFOLDStatics::GetPlayerParty(GetWorld());
	return Party && Actor.GetEntityInstance() && Party->ContainsMember(Actor.GetEntityInstance()->GetInstanceID());
}

bool UFOLDCommunity::CanTrade(const AFOLDCharacter& Customer, const AFOLDCharacter& Merchant) const
{
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	if (!Modes || Modes->IsInCombat() || Modes->IsChangingMode() || &Customer == &Merchant
		|| Customer.GetWorld() != GetWorld() || Merchant.GetWorld() != GetWorld() || Customer.Health->bDead
		|| !UFOLDCharacterFeaturesFragment::HasFeature(Customer, UFOLDBarterComponent::StaticClass())
		|| !UFOLDCharacterFeaturesFragment::HasFeature(Merchant, UFOLDBarterComponent::StaticClass())) return false;
	const auto* Profile = UFOLDCommunityFragment::Find(Merchant);
	const auto* State = UGameInstance::GetSubsystem<UFOLDWorldStateSubsystem>(GetWorld()->GetGameInstance());
	if (!Profile || !State || !Profile->bMerchant || Merchant.Health->bDead) return false;
	const auto* Current = Profile->Shift(State->GetMinutes());
	return State->Reputation(FactionOf(Merchant)) > Profile->HostileBelow
		&& (Profile->Schedule.IsEmpty() || (Current && Current->bTrading));
}

void UFOLDCommunity::ReportTheft(AFOLDCharacter& Offender, FGameplayTag OwnerFaction)
{
	if (!OwnerFaction.IsValid()) return;
	auto* State = UGameInstance::GetSubsystem<UFOLDWorldStateSubsystem>(GetWorld()->GetGameInstance());
	if (!State) return;
	FFOLDConsequence Crime;
	Crime.KarmaDelta = -FMath::Clamp(GetDefault<UFOLDCampaignSettings>()->TheftPenalty, 0, 100);
	for (const auto& Pair : Homes)
	{
		auto* Witness = Pair.Key.Get();
		const auto* Profile = Witness ? UFOLDCommunityFragment::Find(*Witness) : nullptr;
		if (Profile && !IsCompanion(*Witness) && FactionOf(*Witness) == OwnerFaction
			&& CanSee(*Witness, Offender, Profile->SightRadius))
		{
			Crime.Faction = OwnerFaction;
			Crime.ReputationDelta = Crime.KarmaDelta;
			if (Profile->ReportedTheftFact.IsValid()) Crime.Add.AddTag(Profile->ReportedTheftFact);
		}
	}
	State->Apply(Crime);
	Offender.Hero->OnNotice.Broadcast(Crime.Faction.IsValid()
		? NSLOCTEXT("FOLD", "Caught", "Кражу заметили. Репутация снизилась.")
		: NSLOCTEXT("FOLD", "Theft", "Кража. Карма снизилась."));
}

void UFOLDCommunity::Pulse()
{
	auto* World = GetWorld();
	const auto* Experience = UFOLDExperienceManagerComponent::Find(World);
	auto* GI = World->GetGameInstance();
	const auto* Modes = World->GetSubsystem<UFOLDPlayModeSubsystem>();
	if (!GI || !Experience || !Experience->IsReady() || !Experience->GetExperience()->bUseCampaign
		|| !Modes || Modes->IsInCombat() || Modes->IsChangingMode() || UFOLDDialogueSubsystem::IsTalking(World)
		|| IFOLDInteractionView::BlocksCommands(World)) return;
	const auto* Travel = GI->GetSubsystem<ULevelTransitionSubsystem>();
	const auto* Saves = GI->GetSubsystem<UPersistentDataSubsystem>();
	if ((Travel && Travel->HasPendingTravel()) || (Saves && Saves->IsBusy())) return;
	auto* State = GI->GetSubsystem<UFOLDWorldStateSubsystem>();
	auto* Player = Cast<AFOLDCharacter>(UFOLDStatics::GetPlayerCharacter(World));
	if (!State || !Player || Player->Health->bDead || !State->Advance(1)) return;
	UFOLDStatics::RefreshAvailability(*World);
	const auto* Party = UFOLDStatics::GetPlayerParty(World);

	// Commands may create or destroy residents during callbacks.
	TArray<TWeakObjectPtr<AFOLDCharacter>> Residents;
	for (auto It = Homes.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid()) It.RemoveCurrent();
		else Residents.Add(It.Key());
	}
	for (const auto& Weak : Residents)
	{
		auto* Actor = Weak.Get();
		if (!Actor || Actor->Health->bDead || Actor == Player || !IsValid(Player)) continue;
		const auto* Profile = UFOLDCommunityFragment::Find(*Actor);
		if (!Profile) continue;
		const bool bFollower = IsCompanion(*Actor);
		const auto Faction = FactionOf(*Actor);
		const auto Attitude = State->Relation(Faction, FactionOf(*Player)) + State->Reputation(Faction);
		if (!bFollower && Profile->bGuard && Attitude <= Profile->HostileBelow
			&& CanSee(*Actor, *Player, Profile->SightRadius))
		{
			auto* Combat = World->GetSubsystem<UFOLDCombatSubsystem>();
			if (Combat && Combat->StartHostilities(Player, Actor, Actor) && IsValid(Player) && !Profile->HostileNotice.IsEmpty())
				Player->Hero->OnNotice.Broadcast(Profile->HostileNotice);
			return;
		}
		if (Actor->Actions->GetActiveID().IsValid()) continue;
		FVector Goal;
		if (bFollower)
		{
			const auto* Group = Party ? Party->GetOrder().Find(Actor->GetEntityInstance()->GetInstanceID()) : nullptr;
			const auto* Leader = Group ? UFOLDStatics::PartyActor(World, Group->Leader) : nullptr;
			if (!Leader || Leader == Actor || !Profile->GetFollowGoal(*Leader, Actor->GetNavAgentLocation(), Goal)) continue;
		}
		else
		{
			const auto* Current = Profile->Shift(State->GetMinutes());
			if (!Current) continue;
			Goal = Homes.FindRef(Weak) + Current->Offset;
			if (FVector::Dist2D(Goal, Actor->GetNavAgentLocation()) < Profile->FollowRange * 0.5f) continue;
		}
		FFOLDActionRequest Move;
		Move.ActionTag = FOLDTags::MoveToLocation;
		Move.Hit.Location = Goal;
		Actor->Actions->Submit(Move);
	}
}
