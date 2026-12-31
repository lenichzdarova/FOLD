#include "Actions/FOLDActionComponent.h"
#include "Actions/FOLDTargetAction.h"
#include "Character/FOLDHeroComponent.h"
#include "Entities/FOLDEntityProvider.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "Items/FOLDItem.h"
#include "TimerManager.h"
#include "Dialogue/FOLDDialogueSubsystem.h"
#include "Contracts/FOLDInteractionView.h"
#include "Travel/LevelTransitionSubsystem.h"
#include "GameFramework/Actor.h"
#include "AIController.h"
#include "Character/FOLDCharacterInstance.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityCombat.h"
#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Navigation/FOLDNavigationSubsystem.h"
#include "Engine/World.h"
#include "Core/FOLDPlayModeSubsystem.h"

#include "GameplayAbilities/Abilities/FOLDGameplayAbilityInteract.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityMove.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Character/FOLDCharacterExtensionComponent.h"
#include "Components/GameFrameworkComponentManager.h"
#include "Rules/FOLDRuleScope.h"
#include "World/FOLDWorldState.h"
#include "Core/FOLDLog.h"
#include "Core/FOLDGameplayTags.h"

bool UFOLDActionComponent::CanChangeInitState(UGameFrameworkComponentManager* Manager, FGameplayTag CurrentState,
	FGameplayTag DesiredState) const
{
	if (DesiredState == FOLDTags::Spawned) return GetOwner() != nullptr;
	if (DesiredState == FOLDTags::DataAvailable) return GetOwner()->FindComponentByClass<UAbilitySystemComponent>() != nullptr;
	return Manager->HasFeatureReachedInitState(GetOwner(), UFOLDCharacterExtensionComponent::FeatureName, DesiredState);
}

void UFOLDActionComponent::HandleChangeInitState(UGameFrameworkComponentManager* Manager, FGameplayTag CurrentState,
	FGameplayTag DesiredState)
{
	if (DesiredState != FOLDTags::GameplayReady) return;
	bStopping = false;
	if (auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>())
	{
		Modes->BeforeModeChange().AddUObject(this, &UFOLDActionComponent::HandleModeChanging);
	}
	AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner(), true);
}

bool UFOLDActionComponent::MeetsRule(FGameplayTag Action, FFOLDRuleScope& Scope) const
{
	const auto* Rule = Rules.Find(Action);
	return !Rule || (Rule->Effect.IsValid() && Scope.Meets(Rule->Condition));
}

void UFOLDActionComponent::ApplyRule(FGameplayTag Action)
{
	if (const auto* Rule = Rules.Find(Action))
	{
		auto* Instance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
		auto* State = Instance ? Instance->GetSubsystem<UFOLDWorldStateSubsystem>() : nullptr;
		if (State) State->Apply(Rule->Effect);
	}
}

EFOLDActionResult UFOLDActionComponent::Evaluate(FFOLDActionRequest Request) const
{
	return Preview(MoveTemp(Request)).Result;
}

FString FFOLDActionPreview::Describe(EFOLDActionResult Result)
{
	switch (Result)
	{
	case EFOLDActionResult::Success: return TEXT("Готово");
	case EFOLDActionResult::AttemptFailed: return TEXT("Попытка не удалась");
	case EFOLDActionResult::Cancelled: return TEXT("Действие отменено");
	case EFOLDActionResult::NotReady: return TEXT("Сейчас действовать нельзя");
	case EFOLDActionResult::InvalidTarget: return TEXT("Цель недоступна");
	case EFOLDActionResult::OutOfRange: return TEXT("Слишком далеко или нет прямой видимости");
	case EFOLDActionResult::NotEnoughActionPoints: return TEXT("Недостаточно ОД");
	case EFOLDActionResult::PathNotFound: return TEXT("Нет пути к цели");
	case EFOLDActionResult::RequirementsNotMet: return TEXT("Условия действия не выполнены");
	default: return TEXT("Не удалось выполнить действие");
	}
}

FFOLDActionPreview UFOLDActionComponent::Preview(FFOLDActionRequest Request) const
{
	FFOLDActionPreview View;
	View.Result = Prepare(Request, View);
	if (View.Reason.IsEmpty()) View.Reason = FFOLDActionPreview::Describe(View.Result);
	return View;
}

static bool PinEntity(AActor* Actor, FGuid& ID)
{
	const auto* Entity = IsValid(Actor) ? IFOLDEntityProvider::Find(Actor) : nullptr;
	if (!ID.IsValid() && Entity) ID = Entity->GetInstanceID();
	return !ID.IsValid() || (Entity && Entity->GetInstanceID() == ID);
}

EFOLDActionResult UFOLDActionComponent::Prepare(FFOLDActionRequest& Request, FFOLDActionPreview& View, bool bArrived) const
{
	auto* ASC = AbilitySystem.Get();
	if (!ASC || bStopping || !HasReachedInitState(FOLDTags::GameplayReady)) return EFOLDActionResult::NotReady;
	auto* GI = GetWorld()->GetGameInstance();
	const auto* Travel = GI ? GI->GetSubsystem<ULevelTransitionSubsystem>() : nullptr;
	const auto* Saves = GI ? GI->GetSubsystem<UPersistentDataSubsystem>() : nullptr;
	const auto* Hero = GetOwner()->FindComponentByClass<UFOLDHeroComponent>();
	if ((Travel && Travel->HasPendingTravel()) || (Saves && Saves->HasPendingLoad())
		|| (Request.bPlayerOrder && (!Hero || !Hero->HasControl())) || !PinEntity(GetOwner(), Request.PerformerID))
		return EFOLDActionResult::Cancelled;
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	const auto* Encounter = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	if (!Modes || Modes->IsApplyingMode() || !Encounter || !Encounter->CanAct(GetOwner())) return EFOLDActionResult::NotReady;
	if (!Request.ActionTag.IsValid() || ASC->HasMatchingGameplayTag(FOLDTags::Dead))
		return EFOLDActionResult::RequirementsNotMet;

	auto* Target = Request.Hit.GetActor();
	const bool bMove = Request.ActionTag == FOLDTags::MoveToLocation.GetTag();
	const bool bAttack = Request.ActionTag == FOLDTags::Attack.GetTag();
	// Interaction options and action rules share a snapshot inside Gather.
	if (bMove)
	{
		auto Scope = FFOLDRuleScope::ForActors(GetOwner(), nullptr);
		if (!MeetsRule(Request.ActionTag, Scope)) return EFOLDActionResult::RequirementsNotMet;
	}
	if (!bMove && !PinEntity(Target, Request.TargetID)) return EFOLDActionResult::InvalidTarget;
	if (bAttack)
	{
		const auto Attack = Encounter->Preview(Cast<AFOLDCharacter>(GetOwner()), Cast<AFOLDCharacter>(Target), Request.Combat);
		View.ActionAP = Attack.Cost;
		return Attack.Result;
	}

	bool bNeedsPath = bMove;
	if (bMove)
	{
		if (Request.Hit.Location.ContainsNaN()) return EFOLDActionResult::InvalidTarget;
		Request.Hit.bBlockingHit = true;
	}
	else
	{
		if (!Request.Hit.bBlockingHit || !IsValid(Target) || Target->GetWorld() != GetWorld())
			return EFOLDActionResult::InvalidTarget;
		FFOLDInteractionQuery Query;
		Query.Interactor = GetOwner();
		Query.Hit = Request.Hit;
		if (const auto* Rule = UFOLDTargetSettings::Find(Request.ActionTag))
		{
			auto* Actor = Cast<AFOLDCharacter>(GetOwner());
			auto Scope = FFOLDRuleScope::ForActors(GetOwner(), Target);
			if (!Actor || !MeetsRule(Request.ActionTag, Scope) || (Modes->IsInCombat() && !Rule->bInCombat))
				return EFOLDActionResult::RequirementsNotMet;
			View.ActionAP = Modes->IsInCombat() ? Rule->AP : 0;
			if (Rule->Operation == EFOLDTargetOperation::Pickup && !Request.ItemID.IsValid())
			{
				auto* Ground = Cast<AFOLDItemActor>(Target);
				const auto* Item = Ground ? Ground->GetItem() : nullptr;
				if (!Item) return EFOLDActionResult::InvalidTarget;
				Request.ItemID = Item->GetInstanceID();
				Request.ExpectedQuantity = Request.Quantity = Item->GetQuantity();
			}
			const auto Check = Rule->Check(*Actor, Request, View);
			if (Check != EFOLDActionResult::Success) return Check;
			Request.Choice.Action = Request.ActionTag;
			Request.Choice.Range = Rule->Range;
			Request.Choice.Label = FText::FromString(Rule->Title);
		}
		else
		{
			const auto Options = FOLDInteraction::Gather(Query);
			const auto* Choice = Options.FindByPredicate([&Request](const FFOLDInteractionOption& Option)
			{
				return Option.Action == Request.ActionTag &&
					(!Request.Choice.Action.IsValid() || Request.Choice.Matches(Option));
			});
			if (!Choice) return EFOLDActionResult::RequirementsNotMet;
			Request.Choice = *Choice;
		}
		bNeedsPath = !FOLDInteraction::InReach(Query, Request.Choice.Range);
	}

	View.bApproach = bNeedsPath;
	if (bArrived && bNeedsPath) return EFOLDActionResult::OutOfRange;
	if (bArrived) return View.CanAfford(FFOLDCostPlan::AvailableActionPoints(*ASC))
		? EFOLDActionResult::Success : EFOLDActionResult::NotEnoughActionPoints;
	const auto* Spec = ASC->FindAbilitySpecFromClass(bMove ? UFOLDGameplayAbilityMove::StaticClass()
		: UFOLDGameplayAbilityInteract::StaticClass());
	if (!Spec || !Spec->Ability) return EFOLDActionResult::NotReady;
	FGameplayTagContainer Failures;
	if (!Spec->Ability->CanActivateAbility(Spec->Handle, ASC->AbilityActorInfo.Get(), nullptr, nullptr, &Failures))
		return Failures.HasTagExact(FOLDTags::CostAP)
			? EFOLDActionResult::NotEnoughActionPoints : EFOLDActionResult::RequirementsNotMet;

	if (bNeedsPath && (!bMove || Modes->IsInCombat()) && !ActiveHandle.IsValid())
	{
		const auto* Pawn = Cast<APawn>(GetOwner());
		auto* Controller = Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
		const auto* Nav = GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>();
		FAIMoveRequest Move = bMove ? FAIMoveRequest(Request.Hit.Location) : FAIMoveRequest(Target);
		FFOLDMovePlan Plan;
		if (!Controller || !Nav || !Nav->PrepareMove(*Controller, Move, bMove ? 0.f : Request.Choice.Range, Plan))
			return EFOLDActionResult::PathNotFound;
		View.MoveAP = Plan.ActionPoints;
	}
	return View.CanAfford(FFOLDCostPlan::AvailableActionPoints(*ASC))
		? EFOLDActionResult::Success : EFOLDActionResult::NotEnoughActionPoints;
}

void UFOLDActionComponent::CommitCombat()
{
	const FGuid ID = Active.RequestID;
	if (!ID.IsValid() || Active.ActionTag != FOLDTags::Attack) return;
	auto* Actor = CastChecked<AFOLDCharacter>(GetOwner());
	auto Request = Active;
	FFOLDActionPreview View;
	const auto Result = Prepare(Request, View);
	if (Active.RequestID != ID) return;
	Active = {};
	const auto* Instance = Actor->CharacterExtension->GetCharacterInstance();
	const auto* Held = Instance ? Instance->Inventory->Gear().Weapon() : nullptr;
	if (Result != EFOLDActionResult::Success || PreparedWeapon != (Held ? Held->GetInstanceID() : FGuid()))
	{
		Actor->Presentation->Interrupt();
		return Notify(ID, Result == EFOLDActionResult::Success ? EFOLDActionResult::Cancelled : Result);
	}
	auto* Executor = Cast<UFOLDAbilitySystemComponent>(AbilitySystem.Get());
	const auto* Spec = Executor ? Executor->FindCombatSpec(Request.Combat) : nullptr;
	if (!Spec || Spec->Handle != PreparedCombatHandle)
	{
		Actor->Presentation->Interrupt();
		return Notify(ID, EFOLDActionResult::Cancelled);
	}
	const auto CombatHandle = Spec->Handle;
	auto* Command = NewObject<UFOLDCombatCommand>(this);
	Command->Choice = Request.Combat;
	Command->Target = Cast<AFOLDCharacter>(Request.Hit.GetActor());
	FGameplayEventData Payload;
	Payload.EventTag = Request.ActionTag;
	Payload.Instigator = GetOwner();
	Payload.Target = Request.Hit.GetActor();
	Payload.OptionalObject = Command;
	EFOLDActionResult Outcome;
	{
		TGuardValue<FGuid> Scope(DispatchingID, ID);
		Executor->TriggerAbilityFromGameplayEvent(CombatHandle, Executor->AbilityActorInfo.Get(),
			Payload.EventTag, &Payload, *Executor);
		Outcome = Command->Result;
		if (Outcome == EFOLDActionResult::Success && IsValid(this))
		{
			Actor->Presentation->Impact(Request.Hit.GetActor());
			ApplyRule(Request.ActionTag);
		}
		else if (IsValid(Actor)) Actor->Presentation->Interrupt();
	}
	Notify(ID, Outcome);
}

void UFOLDActionComponent::FlushQueue()
{
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(QueueTimer);
	auto Removed = MoveTemp(Queue);
	Queue.Reset();
	for (const auto& Entry : Removed) OnFinished.Broadcast(Entry.RequestID, EFOLDActionResult::Cancelled);
}

void UFOLDActionComponent::Notify(FGuid ID, EFOLDActionResult Result)
{
	UE_LOG(LogTemp, Verbose, TEXT("FOLD action %s %s %s"), *GetNameSafe(GetOwner()), *ID.ToString(),
		*UEnum::GetValueAsString(Result));
	if (Result != EFOLDActionResult::Success) FlushQueue();
	OnFinished.Broadcast(ID, Result);
	if (!Queue.IsEmpty() && !GetActiveID().IsValid() && GetWorld())
		QueueTimer = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &ThisClass::ContinueQueue);
}

void UFOLDActionComponent::ContinueQueue()
{
	if (Queue.IsEmpty() || GetActiveID().IsValid()) return;
	auto* World = GetWorld();
	auto* GI = World ? World->GetGameInstance() : nullptr;
	if (bStopping || !GI) return FlushQueue();
	const auto* Travel = GI->GetSubsystem<ULevelTransitionSubsystem>();
	const auto* Saves = GI->GetSubsystem<UPersistentDataSubsystem>();
	if (UFOLDDialogueSubsystem::IsTalking(World) || (Travel && Travel->HasPendingTravel()) || (Saves && Saves->IsBusy())
		|| IFOLDInteractionView::BlocksCommands(World)) return FlushQueue();
	auto Request = MoveTemp(Queue[0]);
	Queue.RemoveAt(0);
	Dispatch(MoveTemp(Request));
}

bool UFOLDActionComponent::Remember(FGuid ID)
{
	if (!ID.IsValid()) return true;
	if (GetActiveID() == ID || RecentRequests.Contains(ID)
		|| Queue.ContainsByPredicate([ID](const auto& Entry) { return Entry.RequestID == ID; })) return false;
	// Only caller-supplied retry tokens need history. Movement orders normally have none.
	if (RecentRequests.Num() >= 128) RecentRequests.RemoveAt(0, 1, EAllowShrinking::No);
	RecentRequests.Add(ID);
	return true;
}

FGuid UFOLDActionComponent::Enqueue(FFOLDActionRequest Request)
{
	if (bStopping || Queue.Num() >= QueueLimit) return {};
	if (!Remember(Request.RequestID)) return {};
	if (Queue.IsEmpty() && !GetActiveID().IsValid()) return Dispatch(MoveTemp(Request));
	if (!Request.RequestID.IsValid()) Request.RequestID = FGuid::NewGuid();
	const FGuid ID = Request.RequestID;
	Queue.Add(MoveTemp(Request));
	return ID;
}

FGuid UFOLDActionComponent::Submit(FFOLDActionRequest Request)
{
	if (!Remember(Request.RequestID)) return {};
	FlushQueue();
	return Dispatch(MoveTemp(Request));
}

FGuid UFOLDActionComponent::Dispatch(FFOLDActionRequest Request)
{
	const FGuid ID = Request.RequestID.IsValid() ? Request.RequestID : FGuid::NewGuid();
	auto Finish = [this, ID](EFOLDActionResult Result)
	{
		Notify(ID, Result);
		return ID;
	};
	const uint64 BeforeEvaluation = SubmissionSerial;
	FFOLDActionPreview View;
	const auto Result = Prepare(Request, View);
	if (BeforeEvaluation != SubmissionSerial) return Finish(EFOLDActionResult::Cancelled);
	if (Result != EFOLDActionResult::Success) return Finish(Result);
	const uint64 Serial = ++SubmissionSerial;
	if (Active.RequestID.IsValid())
	{
		CancelActive();
		if (Serial != SubmissionSerial || ActiveHandle.IsValid()) return Finish(EFOLDActionResult::Cancelled);
		View = {};
		const auto Rechecked = Prepare(Request, View);
		if (Rechecked != EFOLDActionResult::Success) return Finish(Rechecked);
	}
	if (Serial != SubmissionSerial || !AbilitySystem.IsValid() || bStopping) return Finish(EFOLDActionResult::Cancelled);

	if (Request.ActionTag == FOLDTags::Attack.GetTag())
	{
		auto* Actor = CastChecked<AFOLDCharacter>(GetOwner());
		const auto* Character = Actor->CharacterExtension->GetCharacterInstance();
		const auto* Executor = Cast<UFOLDAbilitySystemComponent>(AbilitySystem.Get());
		const auto* Spec = Executor ? Executor->FindCombatSpec(Request.Combat) : nullptr;
		if (!Character || !Spec) return Finish(EFOLDActionResult::NotReady);
		PreparedCombatHandle = Spec->Handle;
		const auto* Item = Character->Inventory->Gear().Weapon();
		PreparedWeapon = Item ? Item->GetInstanceID() : FGuid();
		Request.RequestID = ID;
		Active = Request;
		const float Delay = Actor->Presentation->Prepare(Request.Combat, Request.Hit.GetActor());
		if (Active.RequestID != ID) return ID;
		if (Delay > 0.f) GetWorld()->GetTimerManager().SetTimer(ImpactTimer, this, &ThisClass::CommitCombat, Delay);
		else CommitCombat();
		return ID;
	}

	const bool bMove = Request.ActionTag == FOLDTags::MoveToLocation.GetTag();
	auto* ASC = AbilitySystem.Get();
	const auto* Spec = ASC->FindAbilitySpecFromClass(bMove ? UFOLDGameplayAbilityMove::StaticClass()
		: UFOLDGameplayAbilityInteract::StaticClass());
	if (!Spec) return Finish(EFOLDActionResult::NotReady);
	const auto Handle = Spec->Handle;
	FGameplayEventData Event;
	Event.Instigator = GetOwner();
	Event.Target = Request.Hit.GetActor();
	Event.EventTag = bMove ? FOLDTags::MoveToLocation.GetTag() : FOLDTags::Interact.GetTag();
	if (!bMove)
	{
		auto* Selection = NewObject<UFOLDInteractionRequest>(this);
		Selection->Selection = Request.Choice;
		Selection->CommandID = ID;
		Event.OptionalObject = Selection;
	}
	Event.TargetData.Add(new FGameplayAbilityTargetData_SingleTargetHit(Request.Hit));
	Request.RequestID = ID;
	Active = MoveTemp(Request);
	ActiveHandle = Handle;
	EndListener = ASC->OnAbilityEnded.AddUObject(this, &ThisClass::OnAbilityEnded, ID);
	bPathFailed = false;
	if (!ASC->TriggerAbilityFromGameplayEvent(Handle, ASC->AbilityActorInfo.Get(), Event.EventTag, &Event, *ASC)
		&& SubmissionSerial == Serial && Active.RequestID == ID)
	{
		Complete(EFOLDActionResult::Failed);
	}
	return ID;
}

void UFOLDActionComponent::MarkPathFailure(FGameplayAbilitySpecHandle Handle)
{
	if (ActiveHandle == Handle) bPathFailed = true;
}

void UFOLDActionComponent::OnAbilityEnded(const FAbilityEndedData& Data, FGuid ID)
{
	if (!ID.IsValid() || Active.RequestID != ID || !ActiveHandle.IsValid() || Data.AbilitySpecHandle != ActiveHandle) return;
	if (bPathFailed) Complete(EFOLDActionResult::PathNotFound);
	else if (Data.bWasCancelled) Complete(EFOLDActionResult::Cancelled);
	else if (Active.ActionTag == FOLDTags::MoveToLocation || !InteractionExecutor.IsExplicitlyNull())
		Complete(EFOLDActionResult::Success);
	else StartInteraction();
}

void UFOLDActionComponent::StartInteraction()
{
	const uint64 Serial = SubmissionSerial;
	auto Request = Active;
	FFOLDActionPreview View;
	const auto Check = Prepare(Request, View, true);
	if (Serial != SubmissionSerial || Active.RequestID != Request.RequestID) return;
	if (Check != EFOLDActionResult::Success) return Complete(Check);
	if (const auto* Rule = UFOLDTargetSettings::Find(Request.ActionTag))
	{
		// Detach the approach before effects can broadcast and issue another order.
		auto* ASC = AbilitySystem.Get();
		ASC->OnAbilityEnded.Remove(EndListener);
		EndListener.Reset();
		ActiveHandle = FGameplayAbilitySpecHandle();
		EFOLDActionResult Outcome = EFOLDActionResult::NotEnoughActionPoints;
		auto CommitTarget = [&]()
		{
			Outcome = Rule->Apply(*CastChecked<AFOLDCharacter>(GetOwner()), Request, View);
			return Outcome == EFOLDActionResult::Success || Outcome == EFOLDActionResult::AttemptFailed;
		};
		if (View.ActionAP == 0) CommitTarget();
		else FFOLDCostPlan::TrySpendForAction(*ASC, View.ActionAP, CommitTarget);
		if (Active.RequestID == Request.RequestID) Complete(Outcome);
		return;
	}
	FFOLDInteractionQuery Query;
	Query.Interactor = GetOwner();
	Query.Hit = Request.Hit;
	const auto& Current = Request.Choice;

	// Activation can synchronously complete, cancel, or start a different command.
	const bool bStarted = FOLDInteraction::ActivateResolved(Query, Current,
		[this](UAbilitySystemComponent& Executor, FGameplayAbilitySpecHandle Handle)
		{
			TrackInteraction(Executor, Handle);
		});
	if (!bStarted && Serial == SubmissionSerial && ActiveHandle.IsValid()) Complete(EFOLDActionResult::Failed);
}

void UFOLDActionComponent::TrackInteraction(UAbilitySystemComponent& Executor, FGameplayAbilitySpecHandle Handle)
{
	ActiveHandle = Handle;
	InteractionExecutor = &Executor;
	if (&Executor == AbilitySystem.Get()) return;

	ExecutorListener = Executor.OnAbilityEnded.AddUObject(this, &ThisClass::OnAbilityEnded, Active.RequestID);
	ExecutorActor = Executor.GetOwner();
	if (ExecutorActor.IsValid())
	{
		ExecutorActor->OnEndPlay.AddUniqueDynamic(this, &ThisClass::OnExecutorEndPlay);
	}
}

void UFOLDActionComponent::OnExecutorEndPlay(AActor* Actor, EEndPlayReason::Type Reason)
{
	if (ActiveHandle.IsValid() && ExecutorActor.HasSameIndexAndSerialNumber(TWeakObjectPtr<AActor>(Actor)))
	{
		Complete(EFOLDActionResult::InvalidTarget);
	}
}

void UFOLDActionComponent::Complete(EFOLDActionResult Result)
{
	if (!Active.RequestID.IsValid()) return;
	if (auto* ASC = AbilitySystem.Get()) ASC->OnAbilityEnded.Remove(EndListener);
	EndListener.Reset();
	FFOLDActionRequest Finished = MoveTemp(Active);
	Active = {};
	ActiveHandle = FGameplayAbilitySpecHandle();
	bPathFailed = false;
	if (ExecutorListener.IsValid() && InteractionExecutor.IsValid())
	{
		InteractionExecutor->OnAbilityEnded.Remove(ExecutorListener);
	}
	if (ExecutorActor.IsValid()) ExecutorActor->OnEndPlay.RemoveDynamic(this, &ThisClass::OnExecutorEndPlay);
	ExecutorListener.Reset();
	ExecutorActor.Reset();
	InteractionExecutor.Reset();

	if (Result == EFOLDActionResult::Success && Finished.ActionTag == FOLDTags::MoveToLocation.GetTag())
	{
		auto Scope = FFOLDRuleScope::ForActors(GetOwner(), nullptr);
		if (!MeetsRule(Finished.ActionTag, Scope)) Result = EFOLDActionResult::RequirementsNotMet;
	}
	if (Result == EFOLDActionResult::Success && IsValid(this)) ApplyRule(Finished.ActionTag);
	UE_LOG(LogFOLDAction, Verbose, TEXT("%s %s result %d"), *Finished.RequestID.ToString(),
		*Finished.ActionTag.ToString(), static_cast<int32>(Result));
	if (Finished.bPlayerOrder && Finished.ActionTag != FOLDTags::MoveToLocation && Finished.ActionTag != FOLDTags::Inspect)
	{
		if (auto* Hero = GetOwner()->FindComponentByClass<UFOLDHeroComponent>())
			Hero->OnNotice.Broadcast(FText::FromString(Finished.Choice.Label.ToString() + TEXT(" · ") + FFOLDActionPreview::Describe(Result)));
	}
	Notify(Finished.RequestID, Result);
}

void UFOLDActionComponent::HandleModeChanging()
{
	// A mode change may originate in a synchronous OnFinished listener during Submit.
	++SubmissionSerial;
	CancelActive();
	// Existing Blueprints can also launch movement directly through a GAS event.
	if (auto* ASC = AbilitySystem.Get())
	{
		FGameplayTagContainer MovementTags;
		MovementTags.AddTag(FOLDTags::MoveToLocation);
		MovementTags.AddTag(FOLDTags::Interact);
		ASC->CancelAbilities(&MovementTags, nullptr, nullptr);
	}
}

void UFOLDActionComponent::ReleaseControl(bool bKeepMove)
{
	if (bKeepMove && Active.ActionTag == FOLDTags::MoveToLocation) FlushQueue();
	else CancelActive();
}

void UFOLDActionComponent::CancelActive()
{
	FlushQueue();
	if (Active.ActionTag == FOLDTags::Attack && Active.RequestID.IsValid())
	{
		GetWorld()->GetTimerManager().ClearTimer(ImpactTimer);
		const auto ID = Active.RequestID;
		Active = {};
		if (auto* Actor = Cast<AFOLDCharacter>(GetOwner())) Actor->Presentation->Interrupt();
		Notify(ID, EFOLDActionResult::Cancelled);
		return;
	}
	if (!ActiveHandle.IsValid()) return;
	const auto Handle = ActiveHandle;
	const uint64 Serial = SubmissionSerial;
	auto* Executor = InteractionExecutor.IsExplicitlyNull() ? AbilitySystem.Get() : InteractionExecutor.Get();
	if (Executor) Executor->CancelAbilityHandle(Handle);
	if (Serial == SubmissionSerial && ActiveHandle.IsValid()) Complete(EFOLDActionResult::Cancelled);
}

void UFOLDActionComponent::Shutdown()
{
	if (bStopping) return;
	bStopping = true;
	if (auto* Modes = GetWorld() ? GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>() : nullptr)
	{
		Modes->BeforeModeChange().RemoveAll(this);
	}
	CancelActive();
	if (auto* ASC = AbilitySystem.Get()) ASC->OnAbilityEnded.Remove(EndListener);
	AbilitySystem.Reset();
}

void UFOLDActionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	Shutdown();
	Super::EndPlay(Reason);
}
