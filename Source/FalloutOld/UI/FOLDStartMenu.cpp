#include "UI/FOLDStartMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDGameData.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "FOLDStartMenu"

void UFOLDStartMenu::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	bCloseOnBack = false;
	auto* Background = WidgetTree->ConstructWidget<UBorder>();
	Background->SetBrushColor(FLinearColor(0.008f, 0.014f, 0.011f));
	Background->SetHorizontalAlignment(HAlign_Center);
	Background->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Background;
	auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Background->SetContent(Column);

	auto AddLabel = [this](const FText& Text)
	{
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(Text);
		Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.65f, 0.92f, 0.46f)));
		Label->SetJustification(ETextJustify::Center);
		return Label;
	};
	Column->AddChildToVerticalBox(AddLabel(LOCTEXT("Title", "F O L D")))->SetPadding(FMargin(24.f));
	auto AddButton = [this, Column, &AddLabel](const FText& Text)
	{
		auto* Button = WidgetTree->ConstructWidget<UButton>();
		Button->SetBackgroundColor(FLinearColor(0.08f, 0.16f, 0.11f));
		Button->SetContent(AddLabel(Text));
		Column->AddChildToVerticalBox(Button)->SetPadding(FMargin(8.f));
		return Button;
	};
	PlayButton = AddButton(LOCTEXT("Play", "Начать игру"));
	QuitButton = AddButton(LOCTEXT("Quit", "Выйти"));
	PlayButton->OnClicked.AddDynamic(this, &ThisClass::StartGame);
	QuitButton->OnClicked.AddDynamic(this, &ThisClass::QuitGame);
	if (auto* Player = GetOwningPlayer()) Player->SetShowMouseCursor(true);
}

UWidget* UFOLDStartMenu::NativeGetDesiredFocusTarget() const
{
	return PlayButton.Get();
}

void UFOLDStartMenu::StartGame()
{
	const auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	const auto* Data = Manager ? Manager->GetGameData() : nullptr;
	if (!Data || Data->NewGameMap.IsNull()) return;
	// Drop the front-end Experience URL option when entering gameplay.
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, Data->NewGameMap, true);
}

void UFOLDStartMenu::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

#undef LOCTEXT_NAMESPACE
