#include "PlayerController/FOLDNavigationPreview.h"

#include "AIController.h"
#include "AbilitySystemGlobals.h"
#include "Actions/FOLDActionComponent.h"
#include "Engine/World.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameplayAbilities/Costs/FOLDAbilityCost.h"
#include "PlayerController/FOLDCursorComponent.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "PlayerController/FOLDSelectionComponent.h"

UFOLDNavigationPreview::UFOLDNavigationPreview()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UFOLDNavigationPreview::BeginPlay()
{
	Super::BeginPlay();
	const auto* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalController()) return;
	if (auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>())
	{
		Modes->OnModeChanged.AddUniqueDynamic(this, &ThisClass::ModeChanged);
		SetComponentTickEnabled(Modes->IsInCombat());
	}
}

void UFOLDNavigationPreview::EndPlay(const EEndPlayReason::Type Reason)
{
	if (auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>())
		Modes->OnModeChanged.RemoveDynamic(this, &ThisClass::ModeChanged);
	Clear();
	Super::EndPlay(Reason);
}

void UFOLDNavigationPreview::ModeChanged(EFOLDPlayMode, EFOLDPlayMode Current)
{
	Clear();
	SetComponentTickEnabled(Current == EFOLDPlayMode::Combat);
}

void UFOLDNavigationPreview::Clear()
{
	CellSize = 0.f;
	Target.Reset();
	bSearching = false;
	CostLabel.Reset();
	Agent.Reset();
	DisplayedCells.Reset();
	PendingArea = {};
	RefreshAreaAt = 0.;
	bHasHover = false;
	Plan = {};
	Search = {};
}

void UFOLDNavigationPreview::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	auto* PC = Cast<APlayerController>(GetOwner());
	auto* Navigation = GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>();
	if (!PC || !Navigation || !Navigation->IsInCombat()) return Clear();

	const auto* Selection = PC->FindComponentByClass<UFOLDSelectionComponent>();
	const auto* Cursor = PC->FindComponentByClass<UFOLDCursorComponent>();
	auto* Pawn = Selection ? Cast<APawn>(Selection->GetSelected()) : nullptr;
	auto* Controller = IsValid(Pawn) ? Cast<AAIController>(Pawn->GetController()) : nullptr;
	const auto* Actions = Controller ? Pawn->FindComponentByClass<UFOLDActionComponent>() : nullptr;
	if (!Controller || Controller->GetPawn() != Pawn || !Cursor || Cursor->GetFocus().Interactor.Get() != Pawn
		|| UFOLDPrimaryGameLayout::BlocksGameplay(PC) || (Actions && Actions->GetActiveID().IsValid()))
	{
		Clear();
		return;
	}

	const auto* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn, true);
	const int32 Points = ASC ? FFOLDCostPlan::AvailableActionPoints(*ASC) : 0;
	const int32 Cost = Navigation->GetStepCost(*Pawn);
	const FVector Feet = Pawn->GetNavAgentLocation();
	const float Size = Navigation->GetCellSize();
	if (!FMath::IsFinite(Size) || Size < 10.f || Feet.ContainsNaN())
	{
		Clear();
		return;
	}
	if (Agent.Get() != Pawn || Revision != Navigation->GetReservationRevision()
		|| Available != Points || StepCost != Cost || CellSize != Size || !Origin.Equals(Feet, 0.5))
	{
		Clear();
		Agent = Pawn;
		Origin = Feet;
		CellSize = Size;
		Revision = Navigation->GetReservationRevision();
		Available = Points;
		StepCost = Cost;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	UpdateRoute(*Navigation, *Controller, *Cursor, Now);
	UpdateArea(*Navigation, *Pawn, Now);
}

void UFOLDNavigationPreview::UpdateArea(UFOLDNavigationSubsystem& Navigation, APawn& Pawn, double Now)
{
	if (PendingArea.IsComplete())
	{
		if (Now < RefreshAreaAt) return;
		// Include one unaffordable ring. Refresh in a second buffer to avoid flicker.
		const int32 Radius = FMath::Clamp(PreviewRadius, 1, 16);
		const int32 Limit = FMath::Min(Available / StepCost, Radius - 1) + 1;
		if (!Navigation.BeginArea(Pawn, Limit, PendingArea))
		{
			DisplayedCells.Reset();
			RefreshAreaAt = Now + 0.5;
			return;
		}
	}
	if (!Navigation.AdvanceArea(Pawn, FMath::Clamp(ExpansionsPerSearchPerFrame, 1, 64), PendingArea))
	{
		Clear();
		return;
	}
	if (PendingArea.IsComplete())
	{
		DisplayedCells = PendingArea.GetCells();
		RefreshAreaAt = Now + 0.75;
	}
}

void UFOLDNavigationPreview::UpdateRoute(UFOLDNavigationSubsystem& Navigation, AAIController& Controller,
	const UFOLDCursorComponent& Cursor, double Now)
{
	const auto& Focus = Cursor.GetFocus();
	AActor* HitActor = Focus.Hit.GetActor();
	if (Cursor.IsAttack() || !Focus.Hit.bBlockingHit || !IsValid(HitActor) || HitActor == Agent.Get() || Focus.Hit.Location.ContainsNaN())
	{
		bHasHover = false;
		return;
	}

	const auto* Option = Cursor.GetPrimaryOption();
	AActor* Approach = Option ? HitActor : nullptr;
	const float NewRange = Option ? Option->Range : 0.f;
	const FVector Goal = Approach ? Approach->GetActorLocation() : FOLDGrid::Center(Focus.Hit.Location, CellSize);
	const bool bChanged = !bHasHover || Target.Get() != Approach || Range != NewRange || !Destination.Equals(Goal, 1.);
	if (bChanged || (!bSearching && Now >= RefreshPathAt))
	{
		bHasHover = true;
		Target = Approach;
		Destination = Goal;
		Range = NewRange;
		Search = {};
		bSearching = true;
		if (bChanged)
		{
			Status = FOLDGrid::EPathStatus::Searching;
			Plan = {};
			CostLabel = NSLOCTEXT("FOLD", "MovePending", "…").ToString();
		}
	}
	if (!bSearching) return;

	// Keep the last complete route visible while refreshing the same target.
	FFOLDMovePlan Result;
	auto NewStatus = FOLDGrid::EPathStatus::Found;
	if (!Approach || !FOLDInteraction::InReach(Focus, Range))
	{
		const FAIMoveRequest Request = Approach ? FAIMoveRequest(Approach) : FAIMoveRequest(Destination);
		NewStatus = Navigation.AdvanceCombatPath(Controller, Request, Range, Search,
			FMath::Clamp(ExpansionsPerSearchPerFrame, 1, 64), Result);
	}
	if (NewStatus == FOLDGrid::EPathStatus::Searching) return;
	Status = NewStatus;
	bSearching = false;
	Plan = MoveTemp(Result);
	RefreshPathAt = Now + 0.5;
	CostLabel = Status == FOLDGrid::EPathStatus::Found
		? FText::Format(NSLOCTEXT("FOLD", "MoveCost", "{0} / {1} ОД"), Plan.ActionPoints, Available).ToString()
		: NSLOCTEXT("FOLD", "MoveBlocked", "Нет пути").ToString();
}

void UFOLDNavigationPreview::Draw(AHUD& HUD, float Width, float Height, float LeftMargin) const
{
	if (!Agent.IsValid() || Width < 1.f || Height < 1.f) return;
	const auto* Navigation = GetWorld()->GetSubsystem<UFOLDNavigationSubsystem>();
	if (!Navigation || !Navigation->IsInCombat() || Revision != Navigation->GetReservationRevision()) return;

	const float Scale = FMath::Clamp(Height / 900.f, 1.f, 2.f);
	const FLinearColor Reachable(0.13f, 0.88f, 0.70f, 0.32f);
	const FLinearColor Beyond(1.f, 0.57f, 0.16f, 0.26f);
	const FLinearColor Route(0.35f, 1.f, 0.84f);
	const FLinearColor Expensive(1.f, 0.63f, 0.19f);
	const FLinearColor Blocked(1.f, 0.22f, 0.15f);
	const FLinearColor Neutral(0.78f, 0.84f, 0.9f);
	const FLinearColor Ink(0.01f, 0.02f, 0.03f, 0.88f);

	const auto Line = [&](const FVector& A, const FVector& B, FLinearColor Color, float Thickness)
	{
		if (A.Z <= 0. || B.Z <= 0.) return;
		HUD.DrawLine(static_cast<float>(A.X), static_cast<float>(A.Y), static_cast<float>(B.X),
			static_cast<float>(B.Y), Color, Thickness * Scale);
	};
	const auto Square = [&](const FVector& Center, FLinearColor Color, float Thickness)
	{
		const double R = CellSize * 0.46;
		const FVector A = HUD.Project(Center + FVector(-R, -R, 0.), true);
		const FVector B = HUD.Project(Center + FVector( R, -R, 0.), true);
		const FVector C = HUD.Project(Center + FVector( R,  R, 0.), true);
		const FVector D = HUD.Project(Center + FVector(-R,  R, 0.), true);
		Line(A, B, Color, Thickness);
		Line(B, C, Color, Thickness);
		Line(C, D, Color, Thickness);
		Line(D, A, Color, Thickness);
	};

	const auto& Cells = DisplayedCells.IsEmpty() ? PendingArea.GetCells() : DisplayedCells;
	for (const auto& Cell : Cells)
	{
		if (FMath::Abs(Cell.Point.Z - Origin.Z) > CellSize) continue;
		Square(Cell.Point, Cell.Steps * StepCost <= Available ? Reachable : Beyond, 1.f);
	}
	if (!bHasHover) return;

	const bool bFound = Status == FOLDGrid::EPathStatus::Found;
	const bool bFailed = Status == FOLDGrid::EPathStatus::Failed;
	const FLinearColor Accent = bFound ? (Plan.ActionPoints <= Available ? Route : Expensive)
		: (bFailed ? Blocked : Neutral);
	FVector Previous = HUD.Project(Origin, true);
	for (const FVector& Point : Plan.Steps)
	{
		const FVector Next = HUD.Project(Point, true);
		Line(Previous, Next, Ink, 5.f);
		Line(Previous, Next, Accent, 2.5f);
		Previous = Next;
	}

	const FVector Marker = !Plan.Steps.IsEmpty() ? Plan.Steps.Last() : Destination;
	if (!Plan.Steps.IsEmpty() || !Target.IsValid()) Square(Marker, Accent, 2.5f);
	const FVector Screen = HUD.Project(Marker, true);
	if (Screen.Z <= 0. || Screen.X < 0. || Screen.X > Width || Screen.Y < 0. || Screen.Y > Height) return;

	float W = 0.f;
	float H = 0.f;
	HUD.GetTextSize(CostLabel, W, H, nullptr, Scale);
	const float Pad = 6.f * Scale;
	const float X = FMath::Clamp(float(Screen.X) + 2.f * Pad, LeftMargin + Pad, FMath::Max(LeftMargin + Pad, Width - W - Pad));
	const float Y = FMath::Clamp(float(Screen.Y) - H - 3.f * Pad, Pad, FMath::Max(Pad, Height - H - Pad));
	HUD.DrawRect(Ink, X - Pad, Y - Pad, W + 2.f * Pad, H + 2.f * Pad);
	HUD.DrawRect(Accent, X - Pad, Y - Pad, 2.f * Scale, H + 2.f * Pad);
	HUD.DrawText(CostLabel, Accent, X, Y, nullptr, Scale, false);
}
