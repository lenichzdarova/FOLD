#include "UI/FOLDHUD.h"
#include "UI/FOLDPartyPanel.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Core/FOLDPlayModeSubsystem.h"
#include "UI/FOLDCharacterConsole.h"

#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDLog.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UI/FOLDHUDLayout.h"
#include "UI/FOLDMenuScreen.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "PlayerController/FOLDNavigationPreview.h"
#include "PlayerController/FOLDCursorComponent.h"

void AFOLDHUD::DrawHUD()
{
	if (PlayerOwner && !UFOLDPrimaryGameLayout::BlocksGameplay(PlayerOwner))
	{
		const float Margin = WidgetHandles.Contains(INDEX_NONE-1)
			? UFOLDPartyPanel::DesignWidth * UWidgetLayoutLibrary::GetViewportScale(this) : 0.f;
		const auto* Cursor = PlayerOwner->FindComponentByClass<UFOLDCursorComponent>();
		float MouseX = 0.f;
		float MouseY = 0.f;
		if (Cursor && !Cursor->GetHint().IsEmpty() && PlayerOwner->GetMousePosition(MouseX, MouseY))
		{
			float W = 0.f;
			float H = 0.f;
			MouseX = FMath::Max(MouseX, Margin);
			GetTextSize(Cursor->GetHint(), W, H, nullptr, 1.f);
			DrawRect(FLinearColor(0.02f, 0.03f, 0.02f, 0.92f), MouseX + 14, MouseY + 18, W + 16, H + 10);
			DrawText(Cursor->GetHint(), FLinearColor(0.72f, 0.95f, 0.47f), MouseX + 22, MouseY + 23);
		}
		if (const auto* Preview = PlayerOwner->FindComponentByClass<UFOLDNavigationPreview>())
		{
			int32 Width = 0;
			int32 Height = 0;
			PlayerOwner->GetViewportSize(Width, Height);
			Preview->Draw(*this, static_cast<float>(Width), static_cast<float>(Height), Margin);
		}
	}
	Super::DrawHUD();
}

void AFOLDHUD::BeginPlay()
{
	Super::BeginPlay();
	if (!PlayerOwner || !PlayerOwner->IsLocalController()) return;
	Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	if (Manager.IsValid())
	{
		ReadyHandle = Manager->CallOrRegisterOnReady(
			UFOLDExperienceManagerComponent::FReadyEvent::FDelegate::CreateUObject(this, &ThisClass::StartUI));
	}
}

void AFOLDHUD::StartUI(const UFOLDExperienceDefinition& Experience)
{
	auto* Root = Cast<UFOLDPrimaryGameLayout>(UPrimaryGameLayout::GetPrimaryGameLayout(PlayerOwner));
	auto* Extensions = GetWorld()->GetSubsystem<UUIExtensionSubsystem>();
	auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>();
	if (!Root || !Extensions || !Modes || !PlayerOwner || !PlayerOwner->GetLocalPlayer())
	{
		UE_LOG(LogFOLDWorld, Error, TEXT("Cannot start HUD. Check CommonGame policy, local player and UIExtension."));
		return;
	}

	RootLayout = Root;
	UClass* LayoutClass = Experience.HUDLayout ? Experience.HUDLayout.Get() : UFOLDHUDLayout::StaticClass();
	if (!Root->PushWidgetToLayerStack<UFOLDHUDLayout>(FOLDTags::LayerGame, LayoutClass))
	{
		UE_LOG(LogFOLDWorld, Error, TEXT("Missing UI.Layer.Game for %s"), *GetNameSafe(LayoutClass));
		return;
	}
	if (Experience.bEnablePlayerControls && Experience.bShowCharacterConsole)
	{
		auto Handle = Extensions->RegisterExtensionAsWidgetForContext(FOLDTags::HUDActions,
			PlayerOwner->GetLocalPlayer(), UFOLDCharacterConsole::StaticClass(), -1);
		if (Handle.IsValid()) WidgetHandles.Add(INDEX_NONE, Handle);
		auto Panel = Extensions->RegisterExtensionAsWidgetForContext(FOLDTags::HUDParty,
			PlayerOwner->GetLocalPlayer(), UFOLDPartyPanel::StaticClass(), -1);
		if (Panel.IsValid()) WidgetHandles.Add(INDEX_NONE-1, Panel);
	}
	Modes->OnModeChanged.AddUniqueDynamic(this, &ThisClass::OnModeChanged);
	RefreshWidgets(Modes->GetMode());

	if (Experience.InitialMenu)
	{
		Root->PushWidgetToLayerStack(FOLDTags::LayerMenu, Experience.InitialMenu.Get());
	}
}

void AFOLDHUD::OnModeChanged(EFOLDPlayMode PreviousMode, EFOLDPlayMode NewMode)
{
	RefreshWidgets(NewMode);
}

void AFOLDHUD::RefreshWidgets(EFOLDPlayMode Mode)
{
	const auto* Experience = Manager.IsValid() ? Manager->GetExperience() : nullptr;
	auto* Extensions = GetWorld()->GetSubsystem<UUIExtensionSubsystem>();
	auto* LocalPlayer = PlayerOwner ? PlayerOwner->GetLocalPlayer() : nullptr;
	if (!Experience || !Extensions || !LocalPlayer) return;

	// Keep persistent widgets alive across combat transitions, including their local UI state.
	const auto& Widgets = Experience->HUDWidgets;
	for (int32 Index = 0; Index < Widgets.Num(); ++Index)
	{
		const auto& Entry = Widgets[Index];
		if (!Entry.Matches(Mode))
		{
			FUIExtensionHandle Removed;
			if (WidgetHandles.RemoveAndCopyValue(Index, Removed)) Removed.Unregister();
		}
		else if (!WidgetHandles.Contains(Index))
		{
			auto Handle = Extensions->RegisterExtensionAsWidgetForContext(Entry.Point, LocalPlayer, Entry.Widget, -1);
			if (Handle.IsValid()) WidgetHandles.Add(Index, Handle);
		}
	}
}

void AFOLDHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Manager.IsValid()) Manager->UnregisterOnReady(ReadyHandle);
	if (auto* Modes = GetWorld()->GetSubsystem<UFOLDPlayModeSubsystem>())
	{
		Modes->OnModeChanged.RemoveDynamic(this, &ThisClass::OnModeChanged);
	}
	for (auto& Pair : WidgetHandles) Pair.Value.Unregister();
	WidgetHandles.Reset();
	if (RootLayout.IsValid()) RootLayout->ClearWorldLayers();
	RootLayout.Reset();
	Super::EndPlay(Reason);
}
