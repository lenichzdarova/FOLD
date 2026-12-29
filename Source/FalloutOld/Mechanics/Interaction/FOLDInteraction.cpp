#include "Mechanics/Interaction/FOLDInteraction.h"

#include "GameplayAbilities/Abilities/FOLDGameplayAbilityInteract.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "Actions/FOLDActionComponent.h"
#include "Rules/FOLDRuleScope.h"
#include "Mechanics/Interaction/Interactable.h"
#include "GameplayAbilities/Abilities/FOLDInteractionAbilities.h"
#include "Core/FOLDGameplayTags.h"
#include "World/FOLDWorldObjects.h"

namespace
{
	UAbilitySystemComponent* GetASC(AActor* Actor)
	{
		return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor, true);
	}

	void Collect(UObject* Provider, const FFOLDInteractionQuery& Query, TArray<FFOLDInteractionOption>& Options)
	{
		if (IsValid(Provider) && Provider->Implements<UFOLDInteractionTarget>())
		{
			Options.Append(IFOLDInteractionTarget::Execute_GatherInteractionOptions(Provider, Query));
		}
	}
}

bool FFOLDInteractionOption::Matches(const FFOLDInteractionOption& Other) const
{
	return Action == Other.Action && Ability == Other.Ability && Executor == Other.Executor;
}

bool FFOLDInteractionOption::Allows(const FGameplayTagContainer& Tags, FFOLDRuleScope& Scope) const
{
	return Action.IsValid() && !Label.IsEmptyOrWhitespace() && Range > 0.f && FMath::IsFinite(Range)
		&& Ability && !Ability->HasAnyClassFlags(CLASS_Abstract)
		&& !Ability->IsChildOf(UFOLDGameplayAbilityInteract::StaticClass())
		&& Tags.HasAll(RequiredTags) && !Tags.HasAny(BlockedTags) && Scope.Meets(Condition);
}

void FOLDInteraction::SortAndDeduplicate(TArray<FFOLDInteractionOption>& Options)
{
	Options.StableSort([](const FFOLDInteractionOption& A, const FFOLDInteractionOption& B)
	{
		if (A.Priority != B.Priority) return A.Priority > B.Priority;
		return A.Action.GetTagName().LexicalLess(B.Action.GetTagName());
	});
	TSet<FGameplayTag> Seen;
	int32 Written = 0;
	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		if (Seen.Contains(Options[Index].Action)) continue;
		Seen.Add(Options[Index].Action);
		if (Written != Index) Options[Written] = MoveTemp(Options[Index]);
		++Written;
	}
	Options.SetNum(Written, EAllowShrinking::No);
}

TArray<FFOLDInteractionOption> FOLDInteraction::Gather(const FFOLDInteractionQuery& Query)
{
	TArray<FFOLDInteractionOption> Options;
	AActor* Target = Query.Hit.GetActor();
	AActor* Source = Query.Interactor.Get();
	if (!IsValid(Source) || !IsValid(Target) || Source == Target || Source->GetWorld() != Target->GetWorld() || !Query.Hit.bBlockingHit) return Options;
	auto* SourceASC = GetASC(Source);
	if (!SourceASC) return Options;

	Collect(Target, Query, Options);
	UFOLDWorldInteraction::Gather(Query, Options);
	TInlineComponentArray<UActorComponent*> Components(Target);
	for (auto* Component : Components) Collect(Component, Query, Options);

	// Bridge existing Blueprint-only targets such as BP_container.
	if (Options.IsEmpty() && Target->Implements<UInteractable>() && !Target->Implements<UFOLDInteractionTarget>())
	{
		auto& Use = Options.AddDefaulted_GetRef();
		Use.Label = NSLOCTEXT("FOLD", "Use", "Использовать");
		Use.Action = FOLDTags::Use;
		Use.Ability = UFOLDUseInteraction::StaticClass();
	}

	FGameplayTagContainer Tags;
	SourceASC->GetOwnedGameplayTags(Tags);
	auto* TargetASC = GetASC(Target);
	const auto* Actions = Source->FindComponentByClass<UFOLDActionComponent>();
	auto Scope = FFOLDRuleScope::ForActors(Source, Target);
	Options.RemoveAll([&](const FFOLDInteractionOption& Option)
	{
		if (!Option.Allows(Tags, Scope)) return true;
		if (Actions && !Actions->MeetsRule(Option.Action, Scope)) return true;
		const bool bOnTarget = Option.Executor == EFOLDInteractionExecutor::Target;
		auto* ASC = bOnTarget ? TargetASC : SourceASC;
		if (!ASC) return true;
		const auto* Spec = ASC->FindAbilitySpecFromClass(Option.Ability);
		if (!Spec) return bOnTarget;
		return Spec->IsActive() || !Spec->Ability || !Spec->Ability->CanActivateAbility(Spec->Handle, ASC->AbilityActorInfo.Get());
	});
	SortAndDeduplicate(Options);
	return Options;
}

bool FOLDInteraction::Resolve(const FFOLDInteractionQuery& Query, const FFOLDInteractionOption& Selection,
	FFOLDInteractionOption& OutOption)
{
	for (const auto& Current : Gather(Query))
	{
		if (Current.Matches(Selection))
		{
			OutOption = Current;
			return true;
		}
	}
	return false;
}

bool FOLDInteraction::InReach(const FFOLDInteractionQuery& Query, float Range)
{
	AActor* Source = Query.Interactor.Get();
	return IsValid(Source) && InReachFrom(Source, Query.Hit.GetActor(), Source->GetActorLocation(), Range);
}

bool FOLDInteraction::InReachFrom(AActor* Source, AActor* Target, const FVector& Origin, float Range)
{
	if (!IsValid(Source) || !IsValid(Target) || !Source->GetWorld() || Source->GetWorld() != Target->GetWorld()) return false;
	if (Origin.ContainsNaN() || !FMath::IsFinite(Range) || Range <= 0.f) return false;
	const FBox Bounds = Target->GetComponentsBoundingBox(false);
	const FVector Point = Bounds.IsValid ? Bounds.GetClosestPointTo(Origin) : Target->GetActorLocation();
	if (FVector::DistSquared(Origin, Point) > FMath::Square(Range)) return false;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FOLDInteraction), false, Source);
	Params.AddIgnoredActor(Target);
	return !Source->GetWorld()->LineTraceTestByChannel(Origin, Point, ECC_Visibility, Params);
}

bool FOLDInteraction::Execute(const FFOLDInteractionQuery& Query, const FFOLDInteractionOption& Selection)
{
	FFOLDInteractionOption Current;
	if (!Resolve(Query, Selection, Current) || !InReach(Query, Current.Range)) return false;
	return ActivateResolved(Query, Current, [](UAbilitySystemComponent&, FGameplayAbilitySpecHandle) {});
}

bool FOLDInteraction::ActivateResolved(const FFOLDInteractionQuery& Query, const FFOLDInteractionOption& Current,
	FBeforeActivation BeforeActivation)
{
	AActor* Target = Query.Hit.GetActor();
	const bool bOnTarget = Current.Executor == EFOLDInteractionExecutor::Target;
	auto* ASC = GetASC(bOnTarget ? Target : Query.Interactor.Get());
	if (!ASC) return false;

	FGameplayEventData Payload;
	Payload.EventTag = Current.Action;
	Payload.Instigator = Query.Interactor.Get();
	Payload.Target = Target;
	Payload.TargetData.Add(new FGameplayAbilityTargetData_SingleTargetHit(Query.Hit));
	if (auto* Spec = ASC->FindAbilitySpecFromClass(Current.Ability))
	{
		// A spec that is already executing has no unique completion event for a second command.
		if (Spec->IsActive()) return false;
		const auto Handle = Spec->Handle;
		BeforeActivation(*ASC, Handle);
		return ASC->TriggerAbilityFromGameplayEvent(Handle, ASC->AbilityActorInfo.Get(),
			Current.Action, &Payload, *ASC);
	}
	if (bOnTarget) return false;
	FGameplayAbilitySpec Temporary(Current.Ability, 1);
	BeforeActivation(*ASC, Temporary.Handle);
	return ASC->GiveAbilityAndActivateOnce(Temporary, &Payload).IsValid();
}
