#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CommonLocalPlayer.h"
#include "Contracts/FOLDInteractionView.h"
#include "Core/Experience/FOLDExperienceDefinition.h"
#include "Core/FOLDGameInstance.h"
#include "Core/FOLDGameMode.h"
#include "Core/FOLDGameplayTags.h"
#include "Dialogue/FOLDDialogueScreen.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameMapsSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "PlayerController/FOLDPlayerController.h"
#include "UI/FOLDGameUIPolicy.h"
#include "UI/FOLDHUDLayout.h"
#include "UI/FOLDInteractionPopup.h"
#include "UI/FOLDMenuScreen.h"
#include "UI/FOLDNoticeWidget.h"
#include "UI/FOLDCharacterConsole.h"
#include "UI/FOLDStartMenu.h"
#include "UIExtensionSystem.h"
#include "Widgets/Layout/SScrollBox.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDUIBootstrapTest, "FOLD.UI.Bootstrap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDUIBootstrapTest::RunTest(const FString& Parameters)
{
	FString Path;
	GConfig->GetString(TEXT("/Script/Engine.Engine"), TEXT("LocalPlayerClassName"), Path, GEngineIni);
	TestEqual(TEXT("CommonGame player"), Path, UCommonLocalPlayer::StaticClass()->GetPathName());
	GConfig->GetString(TEXT("/Script/EngineSettings.GameMapsSettings"), TEXT("GameInstanceClass"), Path, GEngineIni);
	TestEqual(TEXT("Game instance"), Path, UFOLDGameInstance::StaticClass()->GetPathName());
	GConfig->GetString(TEXT("/Script/FalloutOld.FOLDUIManagerSubsystem"), TEXT("DefaultUIPolicyClass"), Path, GGameIni);
	TestEqual(TEXT("Native UI policy"), Path, UFOLDGameUIPolicy::StaticClass()->GetPathName());

	auto* Mode = LoadClass<AFOLDGameMode>(nullptr, *UGameMapsSettings::GetGlobalDefaultGameMode());
	if (!TestNotNull(TEXT("Project GameMode"), Mode)) return false;
	const auto& Controller = Mode->GetDefaultObject<AFOLDGameMode>()->PlayerControllerClass;
	TestTrue(TEXT("Controller notifies CommonGame"), Controller && Controller->IsChildOf(AFOLDPlayerController::StaticClass()));

	TestTrue(TEXT("Controller handles interaction requests"),
		Controller && Controller->ImplementsInterface(UFOLDInteractionView::StaticClass()));
	TestTrue(TEXT("Party and character screens are hosted by CommonUI"),
		UFOLDCharacterScreen::StaticClass()->IsChildOf(UCommonActivatableWidget::StaticClass()));
	TestTrue(TEXT("HUD remains a player extension"),
		UFOLDCharacterConsole::StaticClass()->IsChildOf(UUserWidget::StaticClass()));

	const auto HUDInput = GetDefault<UFOLDHUDLayout>()->GetDesiredInputConfig();
	const auto DialogueInput = GetDefault<UFOLDDialogueScreen>()->GetDesiredInputConfig();
	const auto ActionInput = GetDefault<UFOLDInteractionPopup>()->GetDesiredInputConfig();
	TestTrue(TEXT("HUD keeps point-and-click input"), HUDInput.IsSet()
		&& HUDInput->GetInputMode() == ECommonInputMode::All
		&& HUDInput->GetMouseCaptureMode() == EMouseCaptureMode::CaptureDuringMouseDown
		&& !HUDInput->HideCursorDuringViewportCapture());
	TestTrue(TEXT("Dialogue owns input"), DialogueInput.IsSet() && DialogueInput->GetInputMode() == ECommonInputMode::Menu);
	TestTrue(TEXT("Context menu owns input"), ActionInput.IsSet() && ActionInput->GetInputMode() == ECommonInputMode::Menu);
	auto CheckRouting = [this](UFOLDMenuScreen* Screen)
	{
		bool bRegistered = false;
		const auto Handle = UCommonActivatableWidget::OnRebuilding.AddLambda(
			[&bRegistered, Screen](UCommonActivatableWidget& Widget) { bRegistered |= &Widget == Screen; });
		const auto Root = Screen->TakeWidget();
		UCommonActivatableWidget::OnRebuilding.Remove(Handle);
		TestTrue(*FString::Printf(TEXT("%s registers with CommonUI and accepts focus"), *Screen->GetName()),
			bRegistered && Root->SupportsKeyboardFocus() && Screen->GetDesiredFocusTarget() == Screen);
	};
	CheckRouting(NewObject<UFOLDCharacterScreen>());
	CheckRouting(NewObject<UFOLDStartMenu>());
	CheckRouting(NewObject<UFOLDDialogueScreen>());
	CheckRouting(NewObject<UFOLDInteractionPopup>());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDScreenStateTest, "FOLD.UI.ScreenState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDScreenStateTest::RunTest(const FString& Parameters)
{
	auto* Screen = NewObject<UFOLDCharacterScreen>();
	Screen->Page = EFOLDConsolePage::Barter;
	TWeakPtr<SScrollBox> Old;
	{
		auto Left = Screen->PageList(TEXT("Left"));
		Old = Left;
		auto Right = Screen->PageList(TEXT("Right"));
		Left->SetScrollOffset(96.f);
		Right->SetScrollOffset(288.f);
		Screen->RememberScroll();
	}
	TestFalse(TEXT("Navigation does not retain previous content"), Old.IsValid());
	Screen->Page = EFOLDConsolePage::Loot;
	TestEqual(TEXT("Other page starts at top"), Screen->PageList(TEXT("Left"))->GetScrollOffset(), 0.f);
	Screen->RememberScroll();
	Screen->Page = EFOLDConsolePage::Barter;
	TestEqual(TEXT("Payment side restored"), Screen->PageList(TEXT("Left"))->GetScrollOffset(), 96.f);
	TestEqual(TEXT("Goods side restored"), Screen->PageList(TEXT("Right"))->GetScrollOffset(), 288.f);

	auto* Dialog = NewObject<UFOLDRetroConfirm>();
	auto* Other = NewObject<UFOLDCharacterScreen>();
	Dialog->Attach(*Screen, [this] { AddError(TEXT("Cancelled callback executed")); });
	Dialog->Attach(*Other, [this] { AddError(TEXT("Stale callback executed")); });
	Screen->OnDeactivated().Broadcast();
	TestTrue(TEXT("Reused dialog ignores previous source"), Dialog->Origin.Get() == Other && !!Dialog->Confirm);
	Other->OnDeactivated().Broadcast();
	TestTrue(TEXT("Source closing drops pending confirmation and subscription"),
		!Dialog->Confirm && !Dialog->Origin.IsValid() && !Other->OnDeactivated().IsBoundToObject(Dialog));
	Screen->Message = TEXT("unchanged");
	Screen->Complete(FGuid(), EFOLDActionResult::NotReady);
	TestEqual(TEXT("Inactive screen rejects empty completion"), Screen->Message, FString(TEXT("unchanged")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDHUDSettingsTest, "FOLD.UI.Experience",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDHUDSettingsTest::RunTest(const FString& Parameters)
{
	auto* Experience = NewObject<UFOLDExperienceDefinition>();
	FString Error;
	TestTrue(TEXT("No authored UI required"), Experience->ValidateConfiguration(Error));
	auto& Entry = Experience->HUDWidgets.AddDefaulted_GetRef();
	Entry.Point = FOLDTags::HUDStatus;
	TestFalse(TEXT("Reject empty widget"), Experience->ValidateConfiguration(Error));
	Entry.Widget = UFOLDMenuScreen::StaticClass();
	TestFalse(TEXT("Reject abstract class"), Experience->ValidateConfiguration(Error));
	Entry.Widget = UFOLDNoticeWidget::StaticClass();
	Entry.Point = FOLDTags::LayerGame;
	TestFalse(TEXT("Reject layer as extension point"), Experience->ValidateConfiguration(Error));
	Entry.Point = FOLDTags::HUDStatus;
	TestTrue(TEXT("Valid widget"), Experience->ValidateConfiguration(Error));
	TestTrue(TEXT("Persistent HUD"), Entry.Matches(EFOLDPlayMode::Combat) && Entry.Matches(EFOLDPlayMode::Exploration));
	Entry.Context = EFOLDHUDContext::Combat;
	TestTrue(TEXT("Combat only"), Entry.Matches(EFOLDPlayMode::Combat) && !Entry.Matches(EFOLDPlayMode::Exploration));
	Entry.Context = EFOLDHUDContext::Exploration;
	TestTrue(TEXT("Exploration only"), !Entry.Matches(EFOLDPlayMode::Combat) && Entry.Matches(EFOLDPlayMode::Exploration));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFOLDUIExtensionTest, "FOLD.UI.ExtensionLifetime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFOLDUIExtensionTest::RunTest(const FString& Parameters)
{
	auto* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("World"), World)) return false;
	if (auto* Extensions = World->GetSubsystem<UUIExtensionSubsystem>())
	{
		auto* Owner = NewObject<UCommonLocalPlayer>(GEngine);
		auto* Other = NewObject<UCommonLocalPlayer>(GEngine);
		auto* Experience = NewObject<UFOLDExperienceDefinition>();
		auto& Entry = Experience->HUDWidgets.AddDefaulted_GetRef();
		Entry.Point = FOLDTags::HUDNotices;
		Entry.Widget = UFOLDNoticeWidget::StaticClass();
		FString Error;
		TestTrue(TEXT("Temporary HUD module"), Experience->ValidateConfiguration(Error));
		int32 Added = 0;
		int32 Removed = 0;
		auto Register = [Extensions,&Entry](UObject* Context)
		{
			return Extensions->RegisterExtensionAsWidgetForContext(
				Entry.Point, Context, Entry.Widget, -1);
		};
		auto Widget = Register(Owner);
		auto Point = Extensions->RegisterExtensionPointForContext(
			FOLDTags::HUDNotices, Owner, EUIExtensionPointMatch::ExactMatch, { UUserWidget::StaticClass() },
			FExtendExtensionPointDelegate::CreateLambda(
				[&Added, &Removed](EUIExtensionAction Action, const FUIExtensionRequest&)
				{
					if (Action == EUIExtensionAction::Added) ++Added;
					else ++Removed;
				}));
		TestEqual(TEXT("Late point sees existing widget"), Added, 1);
		auto Foreign = Register(Other);
		Foreign.Unregister();
		TestEqual(TEXT("Other context ignored"), Added, 1);
		TestEqual(TEXT("Other context cannot remove our widget"), Removed, 0);
		Widget.Unregister();
		TestEqual(TEXT("Owned widget removed once"), Removed, 1);
		for (int32 Cycle = 0; Cycle < 10; ++Cycle)
		{
			auto Temporary = Register(Owner);
			Temporary.Unregister();
		}
		TestEqual(TEXT("Balanced after cycling"), Removed, 11);
		Point.Unregister();
		auto Next = Register(Owner);
		Next.Unregister();
		TestEqual(TEXT("Released point stays silent"), Added, 11);
	}
	else
	{
		AddError(TEXT("Missing UIExtension subsystem"));
	}
	World->DestroyWorld(false);
	return true;
}

#endif
