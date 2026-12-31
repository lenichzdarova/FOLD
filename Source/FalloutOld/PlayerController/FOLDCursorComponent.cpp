#include "PlayerController/FOLDCursorComponent.h"

#include "Character/FOLDHeroComponent.h"
#include "PlayerController/FOLDInteractionPresenter.h"
#include "Combat/FOLDCombatSubsystem.h"
#include "GameplayActors/FOLDCharacter.h"
#include "Core/FOLDGameplayTags.h"
#include "Engine/World.h"
#include "UI/FOLDPresentation.h"
#include "Engine/GameViewportClient.h"
#include "PlayerController/PlayerControllerConfig.h"
#include "UI/WidgetCursor.h"
#include "PlayerController/FOLDSelectionComponent.h"
#include "GameFramework/PlayerController.h"

UFOLDCursorComponent::UFOLDCursorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.08f;
}

void UFOLDCursorComponent::Initialize(const UPlayerControllerConfig& InConfig)
{
	auto* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalController() || Config) return;
	Config = &InConfig;
	PC->bShowMouseCursor = true;
	Viewport = PC->GetWorld()->GetGameViewport();
	if (!Viewport.IsValid() || !Config->CursorWidget) return;
	Widget = CreateWidget<UWidgetCursor>(PC, Config->CursorWidget);
	if (!Widget) return;
	SetIcon(FOLDTags::DefaultCursor);
	Viewport->SetSoftwareCursorWidget(EMouseCursor::Default, Widget.Get());
	InstalledCursor = Viewport->GetSoftwareCursorWidget(EMouseCursor::Default);
}

void UFOLDCursorComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	// A new controller can already own this viewport during map travel.
	if (Viewport.IsValid() && InstalledCursor.IsValid()
		&& Viewport->GetSoftwareCursorWidget(EMouseCursor::Default) == InstalledCursor.Pin())
	{
		Viewport->SetSoftwareCursorWidget(EMouseCursor::Default, TSharedPtr<SWidget>());
	}
	InstalledCursor.Reset();
	Viewport.Reset();
	CurrentIcon = {};
	Widget = nullptr;
	Config = nullptr;
	Super::EndPlay(Reason);
}

void UFOLDCursorComponent::SetIcon(FGameplayTag Tag)
{
	if (!Widget || !Config) return;
	if (!Config->CursorIcons.FindRef(Tag)) Tag = FOLDTags::DefaultCursor;
	if (Tag == CurrentIcon) return;
	if (auto* Texture = Config->CursorIcons.FindRef(Tag).Get())
	{
		Widget->SetCursorAppearance(Texture);
		CurrentIcon = Tag;
	}
}

void UFOLDCursorComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	Refresh();
}

void UFOLDCursorComponent::Refresh()
{
	auto* PC = Cast<APlayerController>(GetOwner());
	Focus = {};
	Options.Reset();
	Hint.Reset();
	bAttack = false;
	if (!PC) return;

	auto* Selection = PC->FindComponentByClass<UFOLDSelectionComponent>();
	auto* Hero = Selection ? Selection->ResolveHero() : nullptr;
	auto* View = PC->FindComponentByClass<UFOLDPresentation>();
	if (!Hero || (View && View->BlocksGameplay()))
	{
		if (View) View->Highlight(nullptr);
		SetIcon(FOLDTags::DefaultCursor);
		return;
	}
	Focus.Interactor = Hero->GetOwner();
	PC->GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), true, Focus.Hit);
	auto* Presenter = PC->FindComponentByClass<UFOLDInteractionPresenter>();
	if (Presenter && Presenter->IsAiming())
	{
		const bool bValid = Presenter->UpdateAim(Focus, Hint);
		if (View) View->Highlight(bValid ? Focus.Hit.GetComponent() : nullptr);
		SetIcon(bValid ? FOLDTags::Use.GetTag() : FOLDTags::DefaultCursor.GetTag());
		return;
	}
	const auto* Combat = GetWorld()->GetSubsystem<UFOLDCombatSubsystem>();
	if (Focus.Hit.GetActor() == Hero->GetOwner() && Combat && !Combat->HasEncounter())
	{
		// In an isometric view the player's capsule can cover a visible neighbour.
		// Ignore only that capsule owner. Keep the first obstruction and never click through to the floor.
		FFOLDInteractionQuery Neighbour;
		Neighbour.Interactor = Focus.Interactor;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(FOLDCursorNeighbour), true, Hero->GetOwner());
		if (GetWorld()->LineTraceSingleByChannel(Neighbour.Hit, Focus.Hit.TraceStart, Focus.Hit.TraceEnd,
			ECC_Visibility, Params) && Cast<AFOLDCharacter>(Neighbour.Hit.GetActor()))
		{
			Options = FOLDInteraction::Gather(Neighbour);
			if (!Options.IsEmpty()) Focus = Neighbour;
		}
	}
	else Options = FOLDInteraction::Gather(Focus);
	auto* Source = Cast<AFOLDCharacter>(Focus.Interactor.Get());
	auto* Target = Cast<AFOLDCharacter>(Focus.Hit.GetActor());
	bAttack = Options.IsEmpty() && Combat && Combat->IsHostile(Source, Target);
	if (bAttack)
	{
		const auto Preview = Combat->Preview(Source, Target, {});
		if (Preview.Result == EFOLDActionResult::Success)
			Hint = FString::Printf(TEXT("%s   %d%%   %d ОД"), *Target->CharacterName(), Preview.Chance, Preview.Cost);
		else if (Preview.Result == EFOLDActionResult::OutOfRange) Hint = TEXT("Цель вне досягаемости");
		else if (Preview.Result == EFOLDActionResult::NotEnoughActionPoints) Hint = TEXT("Недостаточно ОД");
		else Hint = TEXT("Атака недоступна");
	}
	else if (!Options.IsEmpty()) Hint = Options[0].Label.ToString();
	if (View) View->Highlight(Hint.IsEmpty() ? nullptr : Focus.Hit.GetComponent());
	FGameplayTag Icon = bAttack ? FOLDTags::Attack.GetTag() : FOLDTags::DefaultCursor.GetTag();
	if (!Options.IsEmpty()) Icon = Options[0].Cursor.IsValid() ? Options[0].Cursor : Options[0].Action;
	SetIcon(Icon);
}
