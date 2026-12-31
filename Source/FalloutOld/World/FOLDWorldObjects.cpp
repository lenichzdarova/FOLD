#include "World/FOLDWorldObjects.h"
#include "Actions/FOLDTargetAction.h"
#include "World/FOLDCommunity.h"
#include "Rules/FOLDRuleScope.h"

#include "Character/FOLDCharacterInstance.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Entities/FOLDEntitySpawnSubsystem.h"
#include "GameplayActors/FOLDCharacter.h"
#include "GameplayAbilities/Abilities/FOLDInteractionAbilities.h"
#include "Mechanics/Interaction/InteractableActorComponent.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"
#include "Travel/LevelTransitionSubsystem.h"
#include "Contracts/FOLDInteractionView.h"
#include "World/FOLDCommunity.h"
#include "World/FOLDWorldState.h"

#define LOCTEXT_NAMESPACE "FOLDWorldObjects"

AFOLDGate::AFOLDGate()
{
	InteractableComponent = CreateDefaultSubobject<UInteractableActorComponent>(TEXT("Interactable component"));
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Hinge")));
	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
	Panel->SetupAttachment(GetRootComponent());
	Panel->SetCanEverAffectNavigation(false);
}

void AFOLDGate::BeginPlay()
{
	Super::BeginPlay();
	SetDoorState(bIsOpened);
	if (!AbilitySystemComponent->FindAbilitySpecFromClass(UFOLDDoorInteraction::StaticClass()))
	{
		AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(UFOLDDoorInteraction::StaticClass(), 1));
	}
}

TArray<FFOLDInteractionOption> AFOLDGate::GatherInteractionOptions_Implementation(
	const FFOLDInteractionQuery& Query) const
{
	TArray<FFOLDInteractionOption> Options;
	if (bIsOpened || CanOpen(Query.Interactor))
	{
		auto& Toggle = Options.AddDefaulted_GetRef();
		Toggle.Action = bIsOpened ? FOLDTags::CloseDoor.GetTag() : FOLDTags::OpenDoor.GetTag();
		Toggle.Cursor = InteractableComponent->InteractionContextTag.IsValid()
			? InteractableComponent->InteractionContextTag : FOLDTags::OpenDoor.GetTag();
		Toggle.Label = bIsOpened ? NSLOCTEXT("FOLD", "Close", "Закрыть") : NSLOCTEXT("FOLD", "Open", "Открыть");
		Toggle.Priority = 100;
		Toggle.Executor = EFOLDInteractionExecutor::Target;
		Toggle.Ability = UFOLDDoorInteraction::StaticClass();
	}
	auto& Inspect = Options.AddDefaulted_GetRef();
	Inspect.Action = FOLDTags::Inspect;
	Inspect.Cursor = FOLDTags::Inspect;
	Inspect.Label = NSLOCTEXT("FOLD", "Inspect", "Осмотреть");
	Inspect.Range = 1200.f;
	Inspect.Ability = UFOLDInspectInteraction::StaticClass();
	return Options;
}

bool AFOLDGate::CanOpen(const AActor* User) const
{
	if (!Key && !BypassSkill.IsValid()) return true;
	const auto* Actor = Cast<AFOLDCharacter>(User);
	const auto* Instance = Actor ? Actor->CharacterExtension->GetCharacterInstance() : nullptr;
	return Instance && CanUnlock(*Instance, UGameInstance::GetSubsystem<UFOLDWorldStateSubsystem>(Actor->GetGameInstance()));
}

bool AFOLDGate::CanUnlock(const UFOLDCharacterInstance& User, const UFOLDWorldStateSubsystem* State) const
{
	if (Key && User.CountItems(Key) > 0) return true;
	const auto* Access = Key ? Cast<UFOLDKeyFragment>(Key->FindFragment(UFOLDKeyFragment::StaticClass())) : nullptr;
	if (State && Access && Access->Permission.IsValid() && State->HasFact(Access->Permission)) return true;
	return BypassSkill.IsValid() && User.ReadStats().Skills.FindRef(BypassSkill) >= Difficulty;
}

void AFOLDGate::SetDoorState(bool bOpened)
{
	bIsOpened = bOpened;
	Panel->SetCollisionEnabled(bOpened ? ECollisionEnabled::QueryOnly : ECollisionEnabled::QueryAndPhysics);
	Panel->SetCollisionResponseToChannel(ECC_Pawn, bOpened ? ECR_Ignore : ECR_Block);
	Panel->SetRelativeRotation(FRotator(0, bOpened ? 90 : 0, 0));
	Panel->SetRelativeLocation(bOpened ? OpenOffset : FVector::ZeroVector);
	if (auto* Area = GetWorld() ? GetWorld()->GetSubsystem<UFOLDCommunity>() : nullptr)
		Area->PassageChanged();
}

void AFOLDGate::PostLoadInit_Implementation()
{
	SetDoorState(bIsOpened);
}

AFOLDStation::AFOLDStation()
{
	Model = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Station"));
	SetRootComponent(Model);
}

TArray<FFOLDInteractionOption> AFOLDStation::GatherInteractionOptions_Implementation(const FFOLDInteractionQuery& Query) const
{
	TArray<FFOLDInteractionOption> Options;
	const auto* Modes = GetWorld() ? GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr;
	if (!Modes || Modes->IsInCombat()) return Options;
	if (!Goods.IsEmpty()) UFOLDWorldInteraction::Offer(Options, FOLDTags::Loot,
		OwnerFaction.IsValid() ? LOCTEXT("Steal", "Чужой ящик — обыскать") : LOCTEXT("Open", "Обыскать ящик"));
	if (!Destination.IsNull()) UFOLDWorldInteraction::Offer(Options, FOLDTags::Travel, LOCTEXT("Travel", "Перейти в другую локацию"));
	else if (Minutes > 0) UFOLDWorldInteraction::Offer(Options, FOLDTags::Wait,
		FText::Format(LOCTEXT("Wait", "Подождать {0} мин."), Minutes));
	return Options;
}

bool AFOLDStation::Take(AFOLDCharacter& Actor, int32 Index, int32 Count)
{
	auto* Instance = Actor.CharacterExtension->GetCharacterInstance();
	auto* Registry = GetGameInstance()->GetSubsystem<UFOLDEntitySubsystem>();
	if (!Instance || !Registry || !Goods.IsValidIndex(Index) || Actor.Health->bDead
		|| GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat()
		|| !FOLDInteraction::InReachFrom(&Actor, this, Actor.GetActorLocation(), FFOLDInteractionOption().Range)) return false;
	const auto Entry = Goods[Index];
	auto Scope = FFOLDRuleScope::ForTarget(Instance, this);
	if (!IsValid(Entry.Item.Get()) || !Entry.Item->Allows(EFOLDItemOperation::PickUp, Scope)) return false;
	// Input providers may have changed the container while evaluating the rule.
	if (!IsValid(this) || !IsValid(&Actor) || !Goods.IsValidIndex(Index)
		|| Goods[Index].Item != Entry.Item || Goods[Index].Amount != Entry.Amount) return false;
	if (Count <= 0 || Count > Entry.Amount || !Instance->Inventory->Adding(Entry.Item, Count).Allowed()) return false;
	auto* Item = Registry->CreateItem(Entry.Item, Count);
	if (!Item) return false;
	if (!Instance->Inventory->Add(Item))
	{
		Registry->ReleaseItem(Item);
		return false;
	}
	Goods[Index].Amount -= Count;
	if (!Goods[Index].Amount) Goods.RemoveAt(Index);
	GetWorld()->GetSubsystem<UFOLDCommunity>()->ReportTheft(Actor, OwnerFaction);
	return true;
}

void UFOLDWorldInteraction::Offer(TArray<FFOLDInteractionOption>& Options, FGameplayTag Tag, const FText& Text)
{
	auto& Option = Options.AddDefaulted_GetRef();
	Option.Action = Tag;
	Option.Label = Text;
	Option.Ability = StaticClass();
}

void UFOLDWorldInteraction::Gather(const FFOLDInteractionQuery& Query, TArray<FFOLDInteractionOption>& Options)
{
	auto* Source = Cast<AFOLDCharacter>(Query.Interactor.Get());
	auto* World = Source ? Source->GetWorld() : nullptr;
	const auto* Modes = World ? World->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr;
	if (!Modes) return;
	if (auto* Pickup = Cast<AFOLDItemActor>(Query.Hit.GetActor()))
	{
		auto* Spawns = World->GetSubsystem<UFOLDEntitySpawnSubsystem>();
		if ((!Modes->IsInCombat() || GetDefault<UFOLDTargetSettings>()->Pickup.bInCombat)
			&& Spawns && Spawns->CanPickUpItem(Pickup, Source->CharacterExtension->GetCharacterInstance()))
			Offer(Options, FOLDTags::PickUp, LOCTEXT("PickUp", "Подобрать"));
		return;
	}
	if (Modes->IsInCombat()) return;
	auto* Other = Cast<AFOLDCharacter>(Query.Hit.GetActor());
	if (!Other || !Other->CharacterExtension->GetCharacterInstance()) return;
	if (Other->Health->bDead)
	{
		Offer(Options, FOLDTags::Loot, LOCTEXT("Loot", "Обыскать тело"));
		return;
	}
	const auto* Society = World->GetSubsystem<UFOLDCommunity>();
	if (!Society) return;
	const auto* Profile = UFOLDCommunityFragment::Find(*Other);
	if (Profile && Profile->bRecruitable)
	{
		const bool bMember = Society->IsCompanion(*Other);
		const auto* Simulation = UGameInstance::GetSubsystem<UFOLDWorldStateSubsystem>(World->GetGameInstance());
		if (!Simulation || !Simulation->CanSetCompanion(Other->CharacterExtension->GetCharacterInstance(), !bMember)) return;
		if (bMember) Offer(Options, FOLDTags::LeaveParty, LOCTEXT("Dismiss", "Расстаться"));
		else Offer(Options, FOLDTags::JoinParty, LOCTEXT("Recruit", "Взять в отряд"));
	}
}

bool UFOLDWorldInteraction::PrepareExecution(const FGameplayEventData* Event)
{
	const auto* Hit = GetTargetHit(Event);
	if (!Hit || !Event || !IsValid(Hit->GetActor())) return false;
	Subject = Hit->GetActor();
	Operation = Event->EventTag;
	return true;
}

void UFOLDWorldInteraction::ExecuteAbility()
{
	auto* Actor = Cast<AFOLDCharacter>(GetAvatarActorFromActorInfo());
	auto* Target = Subject.Get();
	FinishExecution(Actor && Target && !Actor->Health->bDead
		&& !GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>()->IsInCombat()
		&& FOLDInteraction::InReachFrom(Actor, Target, Actor->GetActorLocation(), FFOLDInteractionOption().Range)
		&& Execute(*Actor, *Target));
}

bool UFOLDWorldInteraction::Execute(AFOLDCharacter& Actor, AActor& Target)
{
	auto* GI = GetWorld()->GetGameInstance();
	auto* Instance = Actor.CharacterExtension->GetCharacterInstance();
	if (!GI || !Instance) return false;
	if (Operation == FOLDTags::PickUp)
		return GetWorld()->GetSubsystem<UFOLDEntitySpawnSubsystem>()->PickUpItem(Cast<AFOLDItemActor>(&Target), Instance);
	if (Operation == FOLDTags::Trade || Operation == FOLDTags::Loot)
	{
		if (Operation == FOLDTags::Trade)
		{
			const auto* Merchant = Cast<AFOLDCharacter>(&Target);
			const auto* Society = GetWorld()->GetSubsystem<UFOLDCommunity>();
			if (!Merchant || !Society || !Society->CanTrade(Actor, *Merchant)) return false;
		}
		auto* View = IFOLDInteractionView::Find(GetWorld());
		return View && View->RequestExchange(Actor, Target, Operation == FOLDTags::Trade);
	}
	if (auto* Station = Cast<AFOLDStation>(&Target))
	{
		if (Operation == FOLDTags::Travel)
			return GI->GetSubsystem<ULevelTransitionSubsystem>()->TravelTo(
				Station->Destination, Station->Arrival, Station->Minutes);
		if (Operation == FOLDTags::Wait) return GI->GetSubsystem<UFOLDWorldStateSubsystem>()->Advance(Station->Minutes);
	}
	auto* Other = Cast<AFOLDCharacter>(&Target);
	const auto* Profile = Other ? UFOLDCommunityFragment::Find(*Other) : nullptr;
	if (!Profile || !Profile->bRecruitable || Other->Health->bDead) return false;
	if (Operation != FOLDTags::JoinParty && Operation != FOLDTags::LeaveParty) return false;
	return GI->GetSubsystem<UFOLDWorldStateSubsystem>()->SetCompanion(Other->CharacterExtension->GetCharacterInstance(),
		Operation == FOLDTags::JoinParty);
}

#undef LOCTEXT_NAMESPACE
