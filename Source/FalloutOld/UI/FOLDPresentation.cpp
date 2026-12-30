#include "UI/FOLDPresentation.h"

#include "Character/FOLDCharacterInstance.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "Components/PrimitiveComponent.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "Core/Misc/FOLDStatics.h"
#include "PlayerController/FOLDPlayerView.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "GameplayActors/FOLDCharacter.h"
#include "PlayerController/FOLDSelectionComponent.h"

UFOLDPresentation::UFOLDPresentation()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UFOLDPresentation::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	auto* PC = Cast<APlayerController>(GetOwner());
	auto* Camera = PC ? Cast<AFOLDPlayerView>(PC->GetViewTarget()) : nullptr;
	if (!Camera || !CameraTarget.IsValid() || !bFollowCombat)
	{
		SetComponentTickEnabled(false);
		return;
	}
	const FVector Goal = CameraTarget->GetActorLocation();
	const FVector Next = FMath::VInterpTo(Camera->GetActorLocation(), Goal, DeltaTime, CameraSpeed);
	Camera->SetActorLocation(Next);
	if (Next.Equals(Goal, 1.)) SetComponentTickEnabled(false);
}

void UFOLDPresentation::BeginPlay()
{
	Super::BeginPlay();
	const auto* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalController()) return;
	if (auto* Encounter = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>())
		Encounter->OnTurnChanged.AddUniqueDynamic(this, &UFOLDPresentation::TurnChanged);
	if (auto* Local = PC->FindComponentByClass<UFOLDSelectionComponent>())
	{
		Local->OnSelectionChanged.AddUObject(this,&ThisClass::SelectionChanged);
		Local->ResolveHero();
		SelectionChanged();
	}
}

void UFOLDPresentation::SelectionChanged()
{
	Highlight(nullptr);
	auto* Selection = GetOwner()->FindComponentByClass<UFOLDSelectionComponent>();
	Observe(Selection ? Cast<AFOLDCharacter>(Selection->GetSelected()) : nullptr);
}

void UFOLDPresentation::Observe(AFOLDCharacter* Character)
{
	if (Observed.Get() == Character) return;
	if (auto* Old = Observed.Get()) Old->Health->OnHealthChanged.RemoveDynamic(this, &UFOLDPresentation::HealthChanged);
	Observed = Character;
	if (Character) Character->Health->OnHealthChanged.AddUniqueDynamic(this, &UFOLDPresentation::HealthChanged);
}

void UFOLDPresentation::TurnChanged(AFOLDCharacter* Character)
{
	if (!Character) UFOLDStatics::RefreshAvailability(*GetWorld());
	auto* Selection = GetOwner()->FindComponentByClass<UFOLDSelectionComponent>();
	if (Selection)
	{
		Selection->ResolveHero();
		auto* Member = Cast<AFOLDCharacter>(Selection->GetSelected());
		Observe(Member);
		if (!Character) Character = Member;
	}
	if (!IsValid(Character)) return;
	CameraTarget = Character;
	SetComponentTickEnabled(bFollowCombat);
}

void UFOLDPresentation::HealthChanged(float Previous, float Current)
{
	if (Observed.IsValid()) OnReaction.Broadcast(Observed.Get(), Current - Previous);
}

FFOLDCharacterView UFOLDPresentation::ReadCharacter(AFOLDCharacter* Character) const
{
	FFOLDCharacterView View;
	if (!IsValid(Character) || Character->GetWorld() != GetWorld()) return View;
	const auto* Instance = Character->CharacterExtension->GetCharacterInstance();
	const auto* ASC = Character->GetAbilitySystemComponent();
	if (!Instance || !ASC) return View;
	View.ID = Instance->GetInstanceID();
	View.Level = Instance->Progression.Level();
	View.SkillPoints = Instance->Progression.SkillPoints;
	View.AvailablePerks = Instance->AvailablePerks();
	View.Health = ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute());
	const auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	View.bUsesActionPoints = Modes && Modes->IsInCombat();
	if (View.bUsesActionPoints)
		View.Points = ASC->GetNumericAttribute(UFOLDActionPointSet::GetCurrentPointsAttribute());
	const auto* Encounter = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	View.bActiveTurn = Encounter && Encounter->GetActive() == Character;
	return View;
}

bool UFOLDPresentation::BlocksGameplay() const
{
	return UFOLDPrimaryGameLayout::BlocksGameplay(Cast<APlayerController>(GetOwner()));
}

void UFOLDPresentation::Highlight(UPrimitiveComponent* Component)
{
	if (BlocksGameplay()) Component = nullptr;
	if (Highlighted.Get() == Component) return;
	if (auto* Old = Highlighted.Get()) Old->SetRenderCustomDepth(false);
	Highlighted.Reset();
	if (IsValid(Component) && !Component->bRenderCustomDepth)
	{
		Component->SetRenderCustomDepth(true);
		Highlighted = Component;
	}
}

void UFOLDPresentation::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto* Encounter = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>())
		Encounter->OnTurnChanged.RemoveDynamic(this, &UFOLDPresentation::TurnChanged);
	if (auto* Local = GetOwner()->FindComponentByClass<UFOLDSelectionComponent>())
		Local->OnSelectionChanged.RemoveAll(this);
	Observe(nullptr);
	Highlight(nullptr);
	Super::EndPlay(Reason);
}
