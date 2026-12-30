#include "UI/FOLDStartMenu.h"
#include "SaveGame/PersistentDataSubsystem.h"
#include "SaveGame/FOLDSlotStorage.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Core/Experience/FOLDExperienceManagerComponent.h"
#include "Core/FOLDGameData.h"
#include "GameplayActors/FOLDCharacterDefinition.h"
#include "Core/FOLDGameplayTags.h"
#include "Core/FOLDCampaignSettings.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/FOLDCharacterConsole.h"
#include "UI/FOLDPrimaryGameLayout.h"
#include "UI/FOLDRetroCanvas.h"
#include "Widgets/SNullWidget.h"

using namespace FOLDRetro;

FString FOLDRetro::SlotMessage(EFOLDSlotResult Result)
{
	switch (Result)
	{
	case EFOLDSlotResult::Saved: return TEXT("Игра сохранена");
	case EFOLDSlotResult::BackupTravelRequested: return TEXT("Загрузка предыдущей исправной записи…");
	case EFOLDSlotResult::TravelRequested: return TEXT("Загрузка…");
	case EFOLDSlotResult::InvalidName: return TEXT("Недопустимое имя ячейки");
	case EFOLDSlotResult::Busy: return TEXT("Выполняется другое действие");
	case EFOLDSlotResult::NotReady: return TEXT("Недоступно в текущем состоянии игры");
	case EFOLDSlotResult::WriteFailed: return TEXT("Не удалось записать сохранение");
	case EFOLDSlotResult::ReadFailed: return TEXT("Не удалось прочитать сохранение");
	case EFOLDSlotResult::Corrupt: return TEXT("Сохранение повреждено");
	case EFOLDSlotResult::UnsupportedVersion: return TEXT("Несовместимая версия сохранения");
	case EFOLDSlotResult::MissingContent: return TEXT("Не найдена необходимая карта или данные");
	default: return Title(Result);
	}
}

void UFOLDStartMenu::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	bCloseOnBack = false;
}

TSharedRef<SWidget> UFOLDStartMenu::RebuildWidget()
{
	Super::RebuildWidget();
	return SAssignNew(Host,SBox);
}

void UFOLDStartMenu::ReleaseSlateResources(bool bReleaseChildren)
{
	Host.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UFOLDStartMenu::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (auto* Player = GetOwningPlayer()) Player->SetShowMouseCursor(true);
	Show();
}

void UFOLDStartMenu::Show(const FString& Error)
{
	if (!Host) return;
	FFOLDRetroCanvas C(TEXT("Menu"));
	const FString Name = GetDefault<UFOLDCampaignSettings>()->QuickSlotName;
	const bool bExists = FOLDSlotStorage::Exists(Name);
	const auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	const auto* Data = Manager ? Manager->GetGameData() : nullptr;
	const bool bReady = Data && Data->NewGameHero && !Data->NewGameMap.IsNull();
	C.RedKey(73,203,148,TEXT("ПРОДОЛЖИТЬ"),[this,Name]
	{
		Show(SlotMessage(GetGameInstance()->GetSubsystem<UPersistentDataSubsystem>()->LoadGame(Name)));
	},bExists,bExists ? Name : TEXT("Нет сохранения"));
	C.RedKey(73,241,148,TEXT("НОВАЯ ИГРА"),[this]{ StartGame(); },bReady,
		bReady ? TEXT("Создать героя. Сохранения останутся на месте.") : TEXT("Не заданы карта или герой"));
	C.RedKey(73,279,148,TEXT("ЗАГРУЗКА"),[this]{ UFOLDCharacterScreen::Open(GetOwningPlayer(),EFOLDConsolePage::Quick); });
	C.RedKey(73,317,148,TEXT("НАСТРОЙКИ"),[this]{ UFOLDCharacterScreen::Open(GetOwningPlayer(),EFOLDConsolePage::Preferences); });
	C.RedKey(73,355,148,TEXT("ТИТРЫ"),{},false,TEXT("Титры пока не добавлены"));
	C.RedKey(73,393,148,TEXT("ВЫХОД"),[this]
	{
		UKismetSystemLibrary::QuitGame(this,GetOwningPlayer(),EQuitPreference::Quit,false);
	});
	const FString Status = !Error.IsEmpty() ? Error : !bReady ? TEXT("Не заданы карта или герой")
		: !bExists ? TEXT("Нет сохранения") : FString();
	C.Text(18,458,350,28,Status,12,Ivory,true);
	Host->SetContent(C.Finish(this));
	RequestRefreshFocus();
}

void UFOLDStartMenu::StartGame()
{
	const auto* Manager = UFOLDExperienceManagerComponent::Find(GetWorld());
	const auto* Data = Manager ? Manager->GetGameData() : nullptr;
	if (!Data || Data->NewGameMap.IsNull()) return Show(TEXT("Не задана стартовая карта"));
	if (!Data->NewGameHero) return Show(TEXT("Не задан персонаж для новой игры"));
	UFOLDCharacterScreen::OpenDraft(GetOwningPlayer(), *Data->NewGameHero);
}

void UFOLDRetroConfirm::Ask(UCommonActivatableWidget& Source, const FString& Title,
	const FString& Detail, TFunction<void()> Accept)
{
	if (!Source.IsActivated()) return;
	auto* Root = UPrimaryGameLayout::GetPrimaryGameLayout(Source.GetOwningPlayer());
	if (!Root) return;
	Root->PushWidgetToLayerStack<UFOLDRetroConfirm>(FOLDTags::LayerModal, StaticClass(), [&](UFOLDRetroConfirm& Screen)
	{
		Screen.Prompt = Title;
		Screen.Explanation = Detail;
		Screen.Attach(Source, MoveTemp(Accept));
	});
}

void UFOLDRetroConfirm::Attach(UCommonActivatableWidget& Source, TFunction<void()> Accept)
{
	Detach();
	Origin = &Source;
	Confirm = MoveTemp(Accept);
	SourceClosed = Source.OnDeactivated().AddUObject(this, &ThisClass::Cancel);
}

void UFOLDRetroConfirm::Detach()
{
	if (auto* Source = Origin.Get()) Source->OnDeactivated().Remove(SourceClosed);
	SourceClosed.Reset();
	Origin.Reset();
	Confirm = nullptr;
}

void UFOLDRetroConfirm::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	CancelButton = WidgetTree->ConstructWidget<UButton>();
	WidgetTree->RootWidget = CancelButton;
	CancelButton->SetBackgroundColor(FLinearColor(1,.75f,.15f,.12f));
	CancelButton->OnClicked.AddDynamic(this,&ThisClass::Cancel);
}

TSharedRef<SWidget> UFOLDRetroConfirm::RebuildWidget()
{
	Super::RebuildWidget();
	return SAssignNew(Host,SBox);
}

void UFOLDRetroConfirm::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (!Host || !Origin.IsValid() || !Origin->IsActivated()) return Cancel();
	FFOLDRetroCanvas C(TEXT("Confirm"));
	C.Text(29,15,203,26,Prompt,12,Gold,true);
	C.Text(39,58,181,31,Explanation,11);
	C.RedKey(25,117,95,TEXT("ДА"),[this]
	{
		auto Accepted = MoveTemp(Confirm);
		const auto Source = Origin;
		DeactivateWidget();
		if (Source.IsValid() && Source->IsActivated() && Accepted) Accepted();
	});
	C.Art(TEXT("HandButton"),143,117,20,20);
	C.Text(167,117,77,20,TEXT("ОТМЕНА"),10,Gold,true);
	C.Put(142,114,97,26,CancelButton->TakeWidget());
	Host->SetContent(C.Finish(this));
	CancelButton->SetUserFocus(GetOwningPlayer());
	RequestRefreshFocus();
}

void UFOLDRetroConfirm::Cancel()
{
	// A covered source may disappear before the modal finishes activating.
	Detach();
	DeactivateWidget();
}

UWidget* UFOLDRetroConfirm::NativeGetDesiredFocusTarget() const
{
	return CancelButton;
}

void UFOLDRetroConfirm::NativeOnDeactivated()
{
	Detach();
	if (Host) Host->SetContent(SNullWidget::NullWidget);
	Super::NativeOnDeactivated();
}

void UFOLDRetroConfirm::ReleaseSlateResources(bool bReleaseChildren)
{
	Host.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}
