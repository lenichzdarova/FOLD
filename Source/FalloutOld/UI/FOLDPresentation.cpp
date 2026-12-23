#include "UI/FOLDPresentation.h"

#include "Character/FOLDCharacterInstance.h"
#include "Combat/FOLDEncounter.h"
#include "CommonActivatableWidget.h"
#include "Components/PrimitiveComponent.h"
#include "Core/Misc/FOLDStatics.h"
#include "Core/Misc/PlayerView.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayAbilities/Attributes/FOLDActionPointSet.h"
#include "GameplayAbilities/Attributes/FOLDHealthSet.h"
#include "GameplayActors/FOLDCharacter.h"
#include "PlayerController/FOLDSelectionComponent.h"

void UFOLDPresentation::BeginPlay()
{
	Super::BeginPlay();
	const auto* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalController()) return;
	if (auto* Encounter = GetWorld()->GetSubsystem<UFOLDEncounter>())
		Encounter->OnTurnChanged.AddUniqueDynamic(this, &UFOLDPresentation::TurnChanged);
	Observe(Cast<AFOLDCharacter>(UFOLDStatics::GetPlayerCharacter(GetWorld())));
}

void UFOLDPresentation::Observe(AFOLDCharacter* Character)
{
	if (auto* Old = Observed.Get()) Old->Health->OnHealthChanged.RemoveDynamic(this, &UFOLDPresentation::HealthChanged);
	Observed = Character;
	if (Character) Character->Health->OnHealthChanged.AddUniqueDynamic(this, &UFOLDPresentation::HealthChanged);
}

void UFOLDPresentation::TurnChanged(AFOLDCharacter* Character)
{
	if (!Character) Character = Cast<AFOLDCharacter>(UFOLDStatics::GetPlayerCharacter(GetWorld()));
	if (!IsValid(Character)) return;
	auto* PC = Cast<APlayerController>(GetOwner());
	auto* Selection = GetOwner()->FindComponentByClass<UFOLDSelectionComponent>();
	if (Selection && Selection->SelectMember(Character)) Observe(Character);
	if (auto* Camera = PC ? Cast<APlayerView>(PC->GetViewTarget()) : nullptr)
		Camera->SetActorLocation(Character->GetActorLocation());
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
	View.Health = ASC->GetNumericAttribute(UFOLDHealthSet::GetCurrentHealthAttribute());
	View.Points = ASC->GetNumericAttribute(UFOLDActionPointSet::GetCurrentPointsAttribute());
	const auto* Encounter = GetWorld()->GetSubsystem<UFOLDEncounter>();
	View.bActiveTurn = Encounter && Encounter->GetActive() == Character;
	return View;
}

UCommonActivatableWidget* UFOLDPresentation::Push(EFOLDLayer Layer, TSubclassOf<UCommonActivatableWidget> Type)
{
	auto* PC = Cast<APlayerController>(GetOwner());
	if (Layer != EFOLDLayer::HUD && Layer != EFOLDLayer::Menu && Layer != EFOLDLayer::Modal) return nullptr;
	if (bChanging || !PC || !PC->IsLocalController() || !Type || Type->HasAnyClassFlags(CLASS_Abstract)
		|| (Layer == EFOLDLayer::HUD && BlocksGameplay()) || (Layer == EFOLDLayer::Menu && ModalCount)) return nullptr;
	TGuardValue<bool> Guard(bChanging, true);
	auto* Screen = CreateWidget<UCommonActivatableWidget>(PC, Type);
	if (!Screen || !Screen->AddToPlayerScreen(200 + Screens.Num())) return nullptr;

	if (Layer != EFOLDLayer::HUD)
	{
		if (!BlocksGameplay())
		{
			bPreviousCursor = PC->bShowMouseCursor;
			Highlight(nullptr);
		}
		else Screens.Last()->DeactivateWidget();
		if (Layer == EFOLDLayer::Modal) ++ModalCount;
		else ++MenuCount;
		PC->SetShowMouseCursor(true);
		PC->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Screen->TakeWidget()));
	}

	Screens.Add(Screen);
	Screen->OnDeactivated().AddUObject(this, &UFOLDPresentation::OnScreenClosed);
	Screen->ActivateWidget();
	if (!Screen->IsActivated())
	{
		bChanging = false;
		Pop();
		return nullptr;
	}
	return Screen;
}

void UFOLDPresentation::OnScreenClosed()
{
	if (!bChanging && !Screens.IsEmpty() && !Screens.Last()->IsActivated()) Pop();
}

void UFOLDPresentation::RestoreInput()
{
	auto* PC = Cast<APlayerController>(GetOwner());
	if (!PC) return;
	if (BlocksGameplay())
	{
		auto* Previous = Screens.Last().Get();
		Previous->ActivateWidget();
		PC->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Previous->TakeWidget()));
	}
	else
	{
		PC->SetShowMouseCursor(bPreviousCursor);
		PC->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
	}
}

bool UFOLDPresentation::Pop()
{
	if (bChanging || Screens.IsEmpty()) return false;
	TGuardValue<bool> Guard(bChanging, true);
	auto* Screen = Screens.Pop().Get();
	Screen->OnDeactivated().RemoveAll(this);
	Screen->DeactivateWidget();
	Screen->RemoveFromParent();
	if (BlocksGameplay())
	{
		if (ModalCount) --ModalCount;
		else --MenuCount;
		RestoreInput();
	}
	return true;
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
	if (auto* Encounter = GetWorld()->GetSubsystem<UFOLDEncounter>())
		Encounter->OnTurnChanged.RemoveDynamic(this, &UFOLDPresentation::TurnChanged);
	Observe(nullptr);
	Highlight(nullptr);
	while (Pop()) {}
	Super::EndPlay(Reason);
}
