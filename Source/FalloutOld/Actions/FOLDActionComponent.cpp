#include "Actions/FOLDActionComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "Core/FOLDPlayModeSubsystem.h"

#include "GameplayAbilities/Abilities/FOLDGameplayAbilityInteract.h"
#include "GameplayAbilities/Abilities/FOLDGameplayAbilityMove.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Character/FOLDCharacterExtensionComponent.h"
#include "Components/GameFrameworkComponentManager.h"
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
	if (auto* ASC = AbilitySystem.Get())
	{
		EndListener = ASC->OnAbilityEnded.AddUObject(this, &UFOLDActionComponent::OnAbilityEnded);
	}
}

FGuid UFOLDActionComponent::Submit(FFOLDActionRequest Request)
{
	const FGuid ID = Request.RequestID.IsValid() ? Request.RequestID : FGuid::NewGuid();
	auto Reject = [this, ID](EFOLDActionResult Result)
	{
		OnFinished.Broadcast(ID, Result);
		return ID;
	};
	auto* ASC = AbilitySystem.Get();
	if (!ASC || bStopping || !HasReachedInitState(FOLDTags::GameplayReady)) return Reject(EFOLDActionResult::NotReady);
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	if (Modes && Modes->IsApplyingMode()) return Reject(EFOLDActionResult::NotReady);
	if (!Request.ActionTag.IsValid() || ASC->HasMatchingGameplayTag(FOLDTags::Dead))
		return Reject(EFOLDActionResult::RequirementsNotMet);

	const bool bMove = Request.ActionTag == FOLDTags::MoveToLocation.GetTag();
	FGameplayEventData Event;
	Event.Instigator = GetOwner();
	Event.Target = Request.Hit.GetActor();
	Event.EventTag = bMove ? FOLDTags::MoveToLocation.GetTag() : FOLDTags::Interact.GetTag();
	if (bMove)
	{
		if (Request.Hit.Location.ContainsNaN()) return Reject(EFOLDActionResult::InvalidTarget);
		Request.Hit.bBlockingHit = true;
	}
	else
	{
		if (!Request.Hit.bBlockingHit || !IsValid(Request.Hit.GetActor()) || Request.Hit.GetActor()->GetWorld() != GetWorld())
			return Reject(EFOLDActionResult::InvalidTarget);
		FFOLDInteractionQuery Query;
		Query.Interactor = GetOwner();
		Query.Hit = Request.Hit;
		const auto Options = FOLDInteraction::Gather(Query);
		const auto* Choice = Options.FindByPredicate([&Request](const FFOLDInteractionOption& Option)
		{
			return Option.Action == Request.ActionTag &&
				(!Request.Choice.Action.IsValid() || Request.Choice.Matches(Option));
		});
		if (!Choice) return Reject(EFOLDActionResult::RequirementsNotMet);
		Request.Choice = *Choice;
		auto* Selection = NewObject<UFOLDInteractionRequest>(this);
		Selection->Selection = *Choice;
		Event.OptionalObject = Selection;
	}
	Event.TargetData.Add(new FGameplayAbilityTargetData_SingleTargetHit(Request.Hit));
	const auto* Spec = ASC->FindAbilitySpecFromClass(bMove ? UFOLDGameplayAbilityMove::StaticClass()
		: UFOLDGameplayAbilityInteract::StaticClass());
	if (!Spec) return Reject(EFOLDActionResult::NotReady);
	const auto Handle = Spec->Handle;
	const uint64 Serial = ++SubmissionSerial;
	CancelActive();
	// A cancellation listener may have issued a newer command.
	if (Serial != SubmissionSerial || ActiveHandle.IsValid() || !AbilitySystem.IsValid() || bStopping)
		return Reject(EFOLDActionResult::Cancelled);
	Spec = ASC->FindAbilitySpecFromHandle(Handle);
	FGameplayTagContainer Failures;
	if (!Spec || !Spec->Ability || !Spec->Ability->CanActivateAbility(Handle, ASC->AbilityActorInfo.Get(),
		nullptr, nullptr, &Failures))
	{
		return Reject(Failures.HasTagExact(FOLDTags::CostAP)
			? EFOLDActionResult::NotEnoughActionPoints : EFOLDActionResult::RequirementsNotMet);
	}

	Request.RequestID = ID;
	Active = MoveTemp(Request);
	ActiveHandle = Handle;
	bPathFailed = false;
	// AlreadyAtGoal may finish synchronously during activation.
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

void UFOLDActionComponent::OnAbilityEnded(const FAbilityEndedData& Data)
{
	if (!ActiveHandle.IsValid() || Data.AbilitySpecHandle != ActiveHandle) return;
	if (bPathFailed) Complete(EFOLDActionResult::PathNotFound);
	else Complete(Data.bWasCancelled ? EFOLDActionResult::Cancelled : EFOLDActionResult::Success);
}

void UFOLDActionComponent::Complete(EFOLDActionResult Result)
{
	FFOLDActionRequest Finished = MoveTemp(Active);
	Active = {};
	ActiveHandle = FGameplayAbilitySpecHandle();
	bPathFailed = false;
	if (Result == EFOLDActionResult::Success && Finished.ActionTag != FOLDTags::MoveToLocation.GetTag())
	{
		FFOLDInteractionQuery Query;
		Query.Interactor = GetOwner();
		Query.Hit = Finished.Hit;
		TGuardValue<FGuid> Scope(DispatchingID, Finished.RequestID);
		FFOLDInteractionOption Current;
		if (!IsValid(Query.Hit.GetActor())) Result = EFOLDActionResult::InvalidTarget;
		else if (!FOLDInteraction::Resolve(Query, Finished.Choice, Current)) Result = EFOLDActionResult::RequirementsNotMet;
		else if (!FOLDInteraction::InReach(Query, Current.Range)) Result = EFOLDActionResult::OutOfRange;
		else if (!FOLDInteraction::Execute(Query, Current)) Result = EFOLDActionResult::Failed;
	}
	UE_LOG(LogFOLDAction, Verbose, TEXT("%s %s result %d"), *Finished.RequestID.ToString(),
		*Finished.ActionTag.ToString(), static_cast<int32>(Result));
	OnFinished.Broadcast(Finished.RequestID, Result);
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

void UFOLDActionComponent::CancelActive()
{
	if (!ActiveHandle.IsValid()) return;
	const auto Handle = ActiveHandle;
	const uint64 Serial = SubmissionSerial;
	if (auto* ASC = AbilitySystem.Get()) ASC->CancelAbilityHandle(Handle);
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
