#include "Actions/FOLDActionPresentation.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/FOLDCharacterInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Items/FOLDItem.h"
#include "Items/FOLDItemFragments.h"

namespace
{
	const UFOLDActionVisuals* CharacterVisuals(const AFOLDCharacter& Actor)
	{
		const auto* Instance = Actor.GetEntityInstance();
		const auto* Type = Instance ? Instance->GetDefinition() : nullptr;
		return Type ? Cast<UFOLDActionVisuals>(Type->FindFragment(UFOLDActionVisuals::StaticClass())) : nullptr;
	}
}

bool UFOLDActionPresentation::OwnsVisual(const UActorComponent* Component) const
{
	return Attachment && Attachment.Get() == Component;
}

void UFOLDActionPresentation::ClearEquipment()
{
	if (Attachment) Attachment->DestroyComponent();
	Attachment = nullptr;
	auto* Actor = Cast<AFOLDCharacter>(GetOwner());
	if (Actor && LinkedLayer && Actor->GetMesh()->GetAnimInstance())
		Actor->GetMesh()->GetAnimInstance()->UnlinkAnimClassLayers(LinkedLayer);
	LinkedLayer = nullptr;
	Rendered.Invalidate();
}

void UFOLDActionPresentation::Refresh()
{
	auto* Actor = Cast<AFOLDCharacter>(GetOwner());
	auto* Instance = Actor ? Actor->CharacterExtension->GetCharacterInstance() : nullptr;
	const auto* Item = Instance ? Instance->Inventory->Gear().Weapon() : nullptr;
	if (Item && Rendered == Item->GetInstanceID()) return;
	ClearEquipment();
	const auto* Visuals = Item ? Item->Fragment<UFOLDActionVisuals>() : nullptr;
	if (!Visuals) return;
	Rendered = Item->GetInstanceID();
	auto* Body = Actor->GetMesh();
	if (Visuals->Mesh)
	{
		Attachment = NewObject<UStaticMeshComponent>(Actor, NAME_None, RF_Transient);
		Attachment->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Attachment->SetCanEverAffectNavigation(false);
		Attachment->SetStaticMesh(Visuals->Mesh);
		Attachment->SetupAttachment(Body, Visuals->Socket);
		Attachment->SetRelativeTransform(Visuals->Offset);
		Attachment->RegisterComponent();
	}
	if (Visuals->AnimationLayer && Body->GetAnimInstance())
	{
		LinkedLayer = Visuals->AnimationLayer;
		Body->GetAnimInstance()->LinkAnimClassLayers(LinkedLayer);
	}
}

float UFOLDActionPresentation::Prepare(const FFOLDCombatChoice& Choice, AActor* Target)
{
	auto* Actor = CastChecked<AFOLDCharacter>(GetOwner());
	auto* Instance = Actor->CharacterExtension->GetCharacterInstance();
	const auto* Item = Instance ? Instance->Inventory->Gear().Weapon() : nullptr;
	const auto* Visuals = Item && Choice.Action != EFOLDCombatAction::Unarmed ? Item->Fragment<UFOLDActionVisuals>() : nullptr;
	if (!Visuals) Visuals = CharacterVisuals(*Actor);
	auto Kind = Choice.Action;
	if (Kind == EFOLDCombatAction::Default)
	{
		const auto* Weapon = Item ? Item->Fragment<UFOLDWeaponFragment>() : nullptr;
		Kind = Weapon && !Weapon->Modes.IsEmpty() ? Weapon->Modes[0].Action : EFOLDCombatAction::Unarmed;
	}
	if (IsValid(Target))
	{
		const auto Direction = (Target->GetActorLocation() - Actor->GetActorLocation()).GetSafeNormal2D();
		if (!Direction.IsNearlyZero()) Actor->SetActorRotation(Direction.Rotation());
	}
	const auto* Track = Visuals ? Visuals->Actions.Find(Kind) : nullptr;
	if (!Track) return 0.f;
	PendingCue = Track->Cue;
	Playing = Track->Montage;
	if (Playing) Actor->PlayAnimMontage(Playing);
	return FMath::IsFinite(Track->ImpactSeconds) ? FMath::Max(0.f, Track->ImpactSeconds) : 0.f;
}

void UFOLDActionPresentation::Cue(FGameplayTag Tag, AActor* Target)
{
	if (!Tag.IsValid()) return;
	if (auto* ASC = GetOwner()->FindComponentByClass<UAbilitySystemComponent>())
	{
		FGameplayCueParameters Params;
		Params.Instigator = GetOwner();
		Params.Location = IsValid(Target) ? Target->GetActorLocation() : GetOwner()->GetActorLocation();
		ASC->ExecuteGameplayCue(Tag, Params);
	}
}

void UFOLDActionPresentation::Impact(AActor* Target)
{
	const auto Tag = PendingCue;
	Playing = nullptr;
	PendingCue = {};
	Refresh();
	Cue(Tag, Target);
}

void UFOLDActionPresentation::React()
{
	auto* Actor = CastChecked<AFOLDCharacter>(GetOwner());
	if (const auto* Visuals = CharacterVisuals(*Actor))
	{
		if (Visuals->HitReaction && !Actor->Health->bDead) Actor->PlayAnimMontage(Visuals->HitReaction);
		Cue(Visuals->HitCue, Actor);
	}
}

void UFOLDActionPresentation::Interrupt()
{
	auto* Actor = Cast<AFOLDCharacter>(GetOwner());
	auto* Montage = Playing.Get();
	Playing = nullptr;
	PendingCue = {};
	if (Actor && Montage) Actor->StopAnimMontage(Montage);
}

void UFOLDActionPresentation::EndPlay(const EEndPlayReason::Type Reason)
{
	Interrupt();
	ClearEquipment();
	Super::EndPlay(Reason);
}
