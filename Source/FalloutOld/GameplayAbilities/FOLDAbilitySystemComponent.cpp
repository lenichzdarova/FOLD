#include "GameplayAbilities/FOLDAbilitySystemComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "GameplayAbilities/Attributes/FOLDSpecialSet.h"
#include "AbilitySystemGlobals.h"
#include "Actions/FOLDActionComponent.h"
#include "GameplayActors/FOLDIdentityComponent.h"
#include "Core/FOLDGameplayTags.h"
#include "GameplayAbilities/FOLDGameplayEffectContext.h"
#include "GameplayAbilities/FOLDHealthEffects.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"

void UFOLDAbilitySystemComponent::InitializeCharacter(AActor& Character)
{
	InitAbilityActorInfo(&Character, &Character);
	if (!GetSet<UFOLDSpecialSet>()) AddAttributeSetSubobject(NewObject<UFOLDSpecialSet>(&Character));
	if (!GetSet<UFOLDHealthSet>()) AddAttributeSetSubobject(NewObject<UFOLDHealthSet>(&Character));
	if (!GetSet<UFOLDActionPointSet>()) AddAttributeSetSubobject(NewObject<UFOLDActionPointSet>(&Character));
}

void UFOLDAbilitySystemComponent::ApplyAbilityBlockAndCancelTags(const FGameplayTagContainer& AbilityTags,
	UGameplayAbility* RequestingAbility, bool bEnableBlockTags, const FGameplayTagContainer& BlockTags,
	bool bExecuteCancelTags, const FGameplayTagContainer& CancelTags)
{
	auto Blocks = BlockTags;
	auto Cancels = CancelTags;
	if (Relationships) Relationships->Expand(AbilityTags, Blocks, Cancels);
	Super::ApplyAbilityBlockAndCancelTags(AbilityTags, RequestingAbility, bEnableBlockTags, Blocks, bExecuteCancelTags, Cancels);
}

FGameplayEffectContextHandle UFOLDAbilitySystemComponent::MakeEffectContext() const
{
	auto* Context = new FFOLDGameplayEffectContext();
	AActor* Avatar = GetAvatarActor();
	Context->AddInstigator(GetOwnerActor(), Avatar);
	if (Avatar)
	{
		if (auto* Identity = Avatar->FindComponentByClass<UFOLDIdentityComponent>()) Context->SourceID = Identity->GetID();
		if (auto* Actions = Avatar->FindComponentByClass<UFOLDActionComponent>()) Context->ActionID = Actions->GetActiveID();
	}
	return FGameplayEffectContextHandle(Context);
}

bool UFOLDAbilitySystemComponent::ApplyHealthDelta(AActor* TargetActor, float Delta)
{
	if (!IsValid(TargetActor) || !FMath::IsFinite(Delta) || Delta == 0.f) return false;
	auto* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor, true);
	if (!TargetASC || !TargetASC->GetSet<UFOLDHealthSet>()) return false;
	auto* Type = Delta < 0.f ? UFOLDDamageEffect::StaticClass() : UFOLDHealingEffect::StaticClass();
	auto Spec = MakeOutgoingSpec(Type, 1.f, MakeEffectContext());
	if (!Spec.IsValid()) return false;
	Spec.Data->SetSetByCallerMagnitude(Delta < 0.f ? FOLDTags::Damage.GetTag() : FOLDTags::Healing.GetTag(), FMath::Abs(Delta));
	return ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetASC).WasSuccessfullyApplied();
}
