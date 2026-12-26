#include "UI/FOLDLoadingScreen.h"

#include "Core/FOLDGameMode.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameMapsSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FOLDLoadingScreen"

TSharedRef<SWidget> UFOLDLoadingScreen::RebuildWidget()
{
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.008f, 0.014f, 0.011f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox).MaxDesiredWidth(620.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(12.f)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("Title", "F O L D"))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 28))
					.ColorAndOpacity(FLinearColor(0.65f, 0.92f, 0.46f))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(12.f)
				[
					SAssignNew(Status, STextBlock)
					.Text(LOCTEXT("Loading", "Загрузка…"))
					.Justification(ETextJustify::Center)
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SAssignNew(Recovery, SVerticalBox).Visibility(EVisibility::Collapsed)
					+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
					[
						SNew(SButton).HAlign(HAlign_Center).ContentPadding(FMargin(18.f, 8.f))
						.Text(LOCTEXT("Start", "Открыть стартовую карту"))
						.OnClicked_UObject(this, &ThisClass::ReturnToStart)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
					[
						SNew(SButton).HAlign(HAlign_Center).ContentPadding(FMargin(18.f, 8.f))
						.Text(LOCTEXT("Quit", "Выйти из игры"))
						.OnClicked_UObject(this, &ThisClass::Quit)
					]
				]
			]
		];
}

UWorld* UFOLDLoadingScreen::GetLoadingWorld() const
{
	const auto* Instance = GetTypedOuter<UGameInstance>();
	return Instance ? Instance->GetWorld() : GetWorld();
}

void UFOLDLoadingScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Status || !Recovery) return;
	auto* World = GetLoadingWorld();
	const auto* Mode = World ? World->GetAuthGameMode<AFOLDGameMode>() : nullptr;
	if (!Mode || Mode->GetStartupFailure().IsEmpty())
	{
		if (Recovery->GetVisibility() != EVisibility::Collapsed)
		{
			Recovery->SetVisibility(EVisibility::Collapsed);
			Status->SetText(LOCTEXT("Loading", "Загрузка…"));
			RecoveryPlayer.Reset();
		}
		return;
	}

	if (Recovery->GetVisibility() == EVisibility::Collapsed)
	{
		Recovery->SetVisibility(EVisibility::Visible);
		Status->SetText(FText::Format(LOCTEXT("Failed", "Не удалось запустить карту.\n{0}"),
			FText::FromString(Mode->GetStartupFailure())));
	}
	if (auto* Player = World->GetFirstPlayerController(); Player && RecoveryPlayer.Get() != Player)
	{
		RecoveryPlayer = Player;
		Player->SetShowMouseCursor(true);
		Player->SetInputMode(FInputModeUIOnly());
	}
}

FReply UFOLDLoadingScreen::ReturnToStart()
{
	if (auto* World = GetLoadingWorld())
	{
		const FString Map = FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap());
		UGameplayStatics::OpenLevel(World, FName(*Map), true);
	}
	return FReply::Handled();
}

FReply UFOLDLoadingScreen::Quit()
{
	if (auto* World = GetLoadingWorld())
	{
		UKismetSystemLibrary::QuitGame(World, World->GetFirstPlayerController(), EQuitPreference::Quit, false);
	}
	return FReply::Handled();
}

void UFOLDLoadingScreen::ReleaseSlateResources(bool bReleaseChildren)
{
	Status.Reset();
	Recovery.Reset();
	RecoveryPlayer.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

#undef LOCTEXT_NAMESPACE
